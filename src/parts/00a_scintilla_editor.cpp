// ---- Scintilla document editors -------------------------------------------------------------
//
// Document tabs are Scintilla controls (third_party/scintilla): it keeps text
// in a gap buffer with a line index, so files of hundreds of MB open in
// seconds and stay responsive, where RichEdit took minutes.
//
// The rest of the program was written against RichEdit and talks to editors
// with EM_* messages in UTF-16 character positions, with a single '\r' per
// line break. This layer keeps that contract: each document is UTF-8 inside
// Scintilla with CR line ends (the file's own line ending is applied when
// saving), and the RichEdit messages the program sends are answered here,
// converting positions through Scintilla's UTF-16 line index. Colouring,
// folding, margins and highlights use Scintilla directly (see Sci*Syntax,
// SciApplyFolds and ApplyScintillaStyles).

struct SciEditor {
    SciFnDirect fn = nullptr;
    sptr_t ptr = 0;
    LPARAM eventMask = 0;         // the RichEdit event mask the program asked for
    bool forcedModified = false;  // EM_SETMODIFY(TRUE) without an edit
    std::vector<std::pair<Sci_Position, Sci_Position>> pendingInserts;  // typed text to colour like its neighbour
    std::vector<int> markedBookmarks;  // bookmarks shown as markers (1-based lines)
    int marginKey = -1;                // what the margin widths were computed for
};
std::unordered_map<HWND, SciEditor> g_sciEditors;

SciEditor* SciFind(HWND editor) {
    const auto it = g_sciEditors.find(editor);
    return it == g_sciEditors.end() ? nullptr : &it->second;
}

bool IsScintillaEditor(HWND editor) {
    return editor != nullptr && g_sciEditors.find(editor) != g_sciEditors.end();
}

// Calls Scintilla directly (no window message, no subclass in between).
sptr_t Sci(HWND editor, unsigned int message, uptr_t wParam = 0, sptr_t lParam = 0) {
    if (SciEditor* state = SciFind(editor)) return state->fn(state->ptr, message, wParam, lParam);
    return SendMessageW(editor, message, wParam, lParam);
}

constexpr int kSciUtf16 = SC_LINECHARACTERINDEX_UTF16;

// ---- Positions: UTF-16 (the program) <-> UTF-8 bytes (Scintilla) -----------------------------

LONG SciLengthU16(HWND editor) {
    return static_cast<LONG>(Sci(editor, SCI_INDEXPOSITIONFROMLINE, Sci(editor, SCI_GETLINECOUNT), kSciUtf16));
}

LONG SciU16FromByte(HWND editor, Sci_Position position) {
    const Sci_Position length = Sci(editor, SCI_GETLENGTH);
    position = std::clamp<Sci_Position>(position, 0, length);
    const sptr_t line = Sci(editor, SCI_LINEFROMPOSITION, position);
    const sptr_t start = Sci(editor, SCI_POSITIONFROMLINE, line);
    return static_cast<LONG>(Sci(editor, SCI_INDEXPOSITIONFROMLINE, line, kSciUtf16) + Sci(editor, SCI_COUNTCODEUNITS, start, position));
}

Sci_Position SciByteFromU16(HWND editor, LONG position) {
    if (position <= 0) return 0;
    if (position >= SciLengthU16(editor)) return Sci(editor, SCI_GETLENGTH);
    const sptr_t line = Sci(editor, SCI_LINEFROMINDEXPOSITION, position, kSciUtf16);
    const sptr_t start = Sci(editor, SCI_POSITIONFROMLINE, line);
    const sptr_t startU16 = Sci(editor, SCI_INDEXPOSITIONFROMLINE, line, kSciUtf16);
    if (position == startU16) return start;
    return Sci(editor, SCI_POSITIONRELATIVECODEUNITS, start, position - startU16);
}

// ---- Text ---------------------------------------------------------------------------------------

std::wstring SciWideFromUtf8(const char* data, size_t size) {
    if (size == 0) return {};
    std::wstring text(size, L'\0');  // UTF-16 never needs more units than UTF-8 has bytes
    const int written = MultiByteToWideChar(CP_UTF8, 0, data, static_cast<int>(size), text.data(), static_cast<int>(text.size()));
    text.resize(static_cast<size_t>(std::max(0, written)));
    return text;
}

// UTF-8 for inserting: line breaks become the document's single '\r'.
std::string SciUtf8ForInsert(std::wstring_view text) {
    std::wstring normalized;
    const std::wstring_view* source = &text;
    std::wstring_view view;
    if (text.find(L'\n') != std::wstring_view::npos) {
        normalized.reserve(text.size());
        for (size_t i = 0; i < text.size(); ++i) {
            const wchar_t c = text[i];
            if (c == L'\r') {
                normalized += L'\r';
                if (i + 1 < text.size() && text[i + 1] == L'\n') ++i;
            } else if (c == L'\n') {
                normalized += L'\r';
            } else {
                normalized += c;
            }
        }
        view = normalized;
        source = &view;
    }
    if (source->empty()) return {};
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, source->data(), static_cast<int>(source->size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<size_t>(std::max(0, bytes)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, source->data(), static_cast<int>(source->size()), utf8.data(), bytes, nullptr, nullptr);
    return utf8;
}

std::wstring SciTextBytes(HWND editor, Sci_Position start, Sci_Position end) {
    const Sci_Position length = Sci(editor, SCI_GETLENGTH);
    start = std::clamp<Sci_Position>(start, 0, length);
    end = std::clamp<Sci_Position>(end, start, length);
    if (end <= start) return {};
    // The gap moves at most once; then the range is contiguous.
    const char* data = reinterpret_cast<const char*>(Sci(editor, SCI_GETRANGEPOINTER, start, end - start));
    if (data) return SciWideFromUtf8(data, static_cast<size_t>(end - start));
    std::string bytes(static_cast<size_t>(end - start) + 1, '\0');
    Sci_TextRangeFull range{{start, end}, bytes.data()};
    Sci(editor, SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<sptr_t>(&range));
    return SciWideFromUtf8(bytes.data(), static_cast<size_t>(end - start));
}

std::wstring SciText(HWND editor) {
    return SciTextBytes(editor, 0, Sci(editor, SCI_GETLENGTH));
}

std::wstring SciSelectedText(HWND editor) {
    return SciTextBytes(editor, Sci(editor, SCI_GETSELECTIONSTART), Sci(editor, SCI_GETSELECTIONEND));
}

std::wstring SciWithCrLf(std::wstring text) {
    const size_t breaks = static_cast<size_t>(std::count(text.begin(), text.end(), L'\r'));
    if (breaks == 0) return text;
    std::wstring result;
    result.reserve(text.size() + breaks);
    for (const wchar_t c : text) {
        result += c;
        if (c == L'\r') result += L'\n';
    }
    return result;
}

// Replaces the whole text, not undoable, unmodified (like WM_SETTEXT on RichEdit).
void SciSetAllText(HWND editor, std::wstring_view text) {
    const std::string utf8 = SciUtf8ForInsert(text);
    const sptr_t undo = Sci(editor, SCI_GETUNDOCOLLECTION);
    Sci(editor, SCI_SETUNDOCOLLECTION, 0);
    Sci(editor, SCI_CLEARALL);
    if (!utf8.empty()) Sci(editor, SCI_APPENDTEXT, utf8.size(), reinterpret_cast<sptr_t>(utf8.data()));
    Sci(editor, SCI_SETUNDOCOLLECTION, undo);
    Sci(editor, SCI_EMPTYUNDOBUFFER);
    Sci(editor, SCI_SETSAVEPOINT);
    Sci(editor, SCI_GOTOPOS, 0);
    if (SciEditor* state = SciFind(editor)) state->forcedModified = false;
}

void SciReplaceSelection(HWND editor, std::wstring_view text) {
    const std::string utf8 = SciUtf8ForInsert(text);
    Sci(editor, SCI_REPLACESEL, 0, reinterpret_cast<sptr_t>(utf8.c_str()));
}

bool SciCopyToClipboard(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) return false;
    EmptyClipboard();
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    bool done = false;
    if (memory) {
        if (void* target = GlobalLock(memory)) {
            std::memcpy(target, text.c_str(), bytes);
            GlobalUnlock(memory);
            done = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
        }
        if (!done) GlobalFree(memory);
    }
    CloseClipboard();
    return done;
}

LONG SciFindText(HWND editor, WPARAM flags, FINDTEXTEXW* find) {
    if (!find || !find->lpstrText || !*find->lpstrText) return -1;
    const std::string needle = SciUtf8ForInsert(find->lpstrText);
    const LONG total = SciLengthU16(editor);
    LONG from = find->chrg.cpMin < 0 ? total : std::min(find->chrg.cpMin, total);
    LONG to = find->chrg.cpMax < 0 ? total : std::min(find->chrg.cpMax, total);
    const bool down = (flags & FR_DOWN) != 0;
    // RichEdit searches up from cpMin towards cpMax (cpMax < cpMin, or -1 = start).
    if (!down && find->chrg.cpMax < 0) to = 0;
    int searchFlags = 0;
    if (flags & FR_MATCHCASE) searchFlags |= SCFIND_MATCHCASE;
    if (flags & FR_WHOLEWORD) searchFlags |= SCFIND_WHOLEWORD;
    Sci(editor, SCI_SETSEARCHFLAGS, searchFlags);
    Sci(editor, SCI_SETTARGETRANGE, SciByteFromU16(editor, from), SciByteFromU16(editor, to));
    const sptr_t found = Sci(editor, SCI_SEARCHINTARGET, needle.size(), reinterpret_cast<sptr_t>(needle.c_str()));
    if (found < 0) return -1;
    find->chrgText.cpMin = SciU16FromByte(editor, found);
    find->chrgText.cpMax = SciU16FromByte(editor, Sci(editor, SCI_GETTARGETEND));
    return find->chrgText.cpMin;
}

void SciSetSelectionU16(HWND editor, LONG anchor, LONG caret) {
    if (anchor < 0) {
        Sci(editor, SCI_SETEMPTYSELECTION, Sci(editor, SCI_GETCURRENTPOS));
        return;
    }
    if (anchor == 0 && caret < 0) {
        Sci(editor, SCI_SELECTALL);
        return;
    }
    const LONG total = SciLengthU16(editor);
    if (caret < 0 || caret > total) caret = total;
    Sci(editor, SCI_SETSEL, SciByteFromU16(editor, anchor), SciByteFromU16(editor, caret));
}

void SciGetSelectionU16(HWND editor, LONG& start, LONG& end) {
    start = SciU16FromByte(editor, Sci(editor, SCI_GETSELECTIONSTART));
    const Sci_Position endByte = Sci(editor, SCI_GETSELECTIONEND);
    end = endByte == Sci(editor, SCI_GETSELECTIONSTART) ? start : SciU16FromByte(editor, endByte);
}

// Answers a RichEdit message for a Scintilla editor; false = not a RichEdit
// message (the caller passes it on to Scintilla).
bool SciHandleRichEditMessage(HWND editor, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result) {
    SciEditor* state = SciFind(editor);
    if (!state) return false;
    result = 0;
    switch (message) {
    case WM_GETTEXTLENGTH:
        result = SciLengthU16(editor) + static_cast<LONG>(Sci(editor, SCI_GETLINECOUNT)) - 1;  // CR LF, like RichEdit
        return true;
    case WM_GETTEXT: {
        if (wParam == 0 || !lParam) return true;
        const std::wstring text = SciWithCrLf(SciText(editor));
        const size_t count = std::min(text.size(), static_cast<size_t>(wParam) - 1);
        std::memcpy(reinterpret_cast<wchar_t*>(lParam), text.data(), count * sizeof(wchar_t));
        reinterpret_cast<wchar_t*>(lParam)[count] = L'\0';
        result = static_cast<LRESULT>(count);
        return true;
    }
    case WM_SETTEXT:
        SciSetAllText(editor, lParam ? reinterpret_cast<const wchar_t*>(lParam) : L"");
        result = TRUE;
        return true;
    case EM_GETTEXTLENGTHEX: {
        const auto* query = reinterpret_cast<const GETTEXTLENGTHEX*>(wParam);
        result = SciLengthU16(editor);
        if (query && (query->flags & GTL_USECRLF)) result += Sci(editor, SCI_GETLINECOUNT) - 1;
        return true;
    }
    case EM_GETTEXTEX: {
        const auto* query = reinterpret_cast<const GETTEXTEX*>(wParam);
        auto* out = reinterpret_cast<wchar_t*>(lParam);
        if (!query || !out || query->cb < sizeof(wchar_t)) return true;
        std::wstring text = (query->flags & GT_SELECTION) ? SciSelectedText(editor) : SciText(editor);
        if (query->flags & GT_USECRLF) text = SciWithCrLf(std::move(text));
        const size_t count = std::min(text.size(), static_cast<size_t>(query->cb / sizeof(wchar_t)) - 1);
        std::memcpy(out, text.data(), count * sizeof(wchar_t));
        out[count] = L'\0';
        result = static_cast<LRESULT>(count);
        return true;
    }
    case EM_GETTEXTRANGE: {
        auto* range = reinterpret_cast<TEXTRANGEW*>(lParam);
        if (!range || !range->lpstrText) return true;
        const LONG total = SciLengthU16(editor);
        const LONG from = std::clamp(range->chrg.cpMin, 0L, total);
        const LONG to = range->chrg.cpMax < 0 ? total : std::clamp(range->chrg.cpMax, from, total);
        const std::wstring text = SciTextBytes(editor, SciByteFromU16(editor, from), SciByteFromU16(editor, to));
        const size_t count = std::min(text.size(), static_cast<size_t>(to - from));
        std::memcpy(range->lpstrText, text.data(), count * sizeof(wchar_t));
        range->lpstrText[count] = L'\0';
        result = static_cast<LRESULT>(count);
        return true;
    }
    case EM_GETSELTEXT: {
        const std::wstring text = SciSelectedText(editor);
        if (lParam) {
            std::memcpy(reinterpret_cast<wchar_t*>(lParam), text.data(), text.size() * sizeof(wchar_t));
            reinterpret_cast<wchar_t*>(lParam)[text.size()] = L'\0';
        }
        result = static_cast<LRESULT>(text.size());
        return true;
    }
    case EM_GETSEL: {
        LONG start = 0, end = 0;
        SciGetSelectionU16(editor, start, end);
        if (wParam) *reinterpret_cast<DWORD*>(wParam) = static_cast<DWORD>(start);
        if (lParam) *reinterpret_cast<DWORD*>(lParam) = static_cast<DWORD>(end);
        result = (start > 0xFFFF || end > 0xFFFF) ? -1 : MAKELRESULT(start, end);
        return true;
    }
    case EM_EXGETSEL: {
        auto* range = reinterpret_cast<CHARRANGE*>(lParam);
        if (range) SciGetSelectionU16(editor, range->cpMin, range->cpMax);
        return true;
    }
    case EM_SETSEL:
        SciSetSelectionU16(editor, static_cast<LONG>(wParam), static_cast<LONG>(lParam));
        return true;
    case EM_EXSETSEL: {
        const auto* range = reinterpret_cast<const CHARRANGE*>(lParam);
        if (range) SciSetSelectionU16(editor, range->cpMin, range->cpMax);
        LONG start = 0, end = 0;
        SciGetSelectionU16(editor, start, end);
        result = end;
        return true;
    }
    case EM_REPLACESEL:
        SciReplaceSelection(editor, lParam ? reinterpret_cast<const wchar_t*>(lParam) : L"");
        return true;
    case EM_SETTEXTEX: {
        const auto* settings = reinterpret_cast<const SETTEXTEX*>(wParam);
        const wchar_t* text = lParam ? reinterpret_cast<const wchar_t*>(lParam) : L"";
        if (settings && (settings->flags & ST_SELECTION)) SciReplaceSelection(editor, text);
        else SciSetAllText(editor, text);
        result = 1;
        return true;
    }
    case EM_STREAMIN: {
        auto* stream = reinterpret_cast<EDITSTREAM*>(lParam);
        if (!stream || !stream->pfnCallback) return true;
        std::string bytes;
        std::vector<BYTE> chunk(1 << 20);
        for (;;) {
            LONG got = 0;
            stream->dwError = stream->pfnCallback(stream->dwCookie, chunk.data(), static_cast<LONG>(chunk.size()), &got);
            if (stream->dwError != 0 || got <= 0) break;
            bytes.append(reinterpret_cast<const char*>(chunk.data()), static_cast<size_t>(got));
        }
        std::wstring text;
        if (wParam & SF_UNICODE) {
            text.assign(reinterpret_cast<const wchar_t*>(bytes.data()), bytes.size() / sizeof(wchar_t));
        } else {
            const int count = MultiByteToWideChar(CP_ACP, 0, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
            text.resize(static_cast<size_t>(std::max(0, count)));
            MultiByteToWideChar(CP_ACP, 0, bytes.data(), static_cast<int>(bytes.size()), text.data(), count);
        }
        if (wParam & SFF_SELECTION) SciReplaceSelection(editor, text);
        else SciSetAllText(editor, text);
        stream->dwError = 0;
        result = static_cast<LRESULT>(text.size());
        return true;
    }
    case EM_LINEFROMCHAR:
    case EM_EXLINEFROMCHAR: {
        const LONG position = static_cast<LONG>(message == EM_LINEFROMCHAR ? wParam : lParam);
        const Sci_Position byte = position < 0 ? Sci(editor, SCI_GETCURRENTPOS) : SciByteFromU16(editor, position);
        result = Sci(editor, SCI_LINEFROMPOSITION, byte);
        return true;
    }
    case EM_LINEINDEX: {
        const sptr_t lines = Sci(editor, SCI_GETLINECOUNT);
        const sptr_t line = static_cast<int>(wParam) < 0 ? Sci(editor, SCI_LINEFROMPOSITION, Sci(editor, SCI_GETCURRENTPOS))
                                                         : static_cast<sptr_t>(static_cast<int>(wParam));
        result = line >= lines ? -1 : Sci(editor, SCI_INDEXPOSITIONFROMLINE, line, kSciUtf16);
        return true;
    }
    case EM_LINELENGTH: {
        const LONG position = static_cast<LONG>(wParam);
        const sptr_t line = Sci(editor, SCI_LINEFROMPOSITION, position < 0 ? Sci(editor, SCI_GETCURRENTPOS) : SciByteFromU16(editor, position));
        result = SciU16FromByte(editor, Sci(editor, SCI_GETLINEENDPOSITION, line)) - Sci(editor, SCI_INDEXPOSITIONFROMLINE, line, kSciUtf16);
        return true;
    }
    case EM_GETLINE: {
        auto* buffer = reinterpret_cast<wchar_t*>(lParam);
        if (!buffer) return true;
        const size_t capacity = *reinterpret_cast<const WORD*>(buffer);
        const sptr_t line = static_cast<sptr_t>(wParam);
        const std::wstring text = SciTextBytes(editor, Sci(editor, SCI_POSITIONFROMLINE, line), Sci(editor, SCI_GETLINEENDPOSITION, line));
        const size_t count = std::min(capacity, text.size());
        std::memcpy(buffer, text.data(), count * sizeof(wchar_t));
        if (count < capacity) buffer[count] = L'\0';
        result = static_cast<LRESULT>(count);
        return true;
    }
    case EM_GETLINECOUNT:
        result = Sci(editor, SCI_GETLINECOUNT);
        return true;
    case EM_GETFIRSTVISIBLELINE:
        result = Sci(editor, SCI_DOCLINEFROMVISIBLE, Sci(editor, SCI_GETFIRSTVISIBLELINE));
        return true;
    case EM_LINESCROLL: {
        if (lParam != 0) {
            const sptr_t first = Sci(editor, SCI_DOCLINEFROMVISIBLE, Sci(editor, SCI_GETFIRSTVISIBLELINE));
            const sptr_t target = std::max<sptr_t>(0, first + static_cast<LONG>(lParam));
            Sci(editor, SCI_SETFIRSTVISIBLELINE, Sci(editor, SCI_VISIBLEFROMDOCLINE, target));
        }
        if (wParam != 0) Sci(editor, SCI_LINESCROLL, static_cast<int>(wParam), 0);
        result = TRUE;
        return true;
    }
    case EM_SCROLLCARET:
        Sci(editor, SCI_SCROLLCARET);
        return true;
    case EM_GETSCROLLPOS: {
        if (auto* point = reinterpret_cast<POINT*>(lParam)) {
            point->x = static_cast<LONG>(Sci(editor, SCI_GETXOFFSET));
            point->y = static_cast<LONG>(Sci(editor, SCI_GETFIRSTVISIBLELINE) * Sci(editor, SCI_TEXTHEIGHT, 0));
        }
        result = 1;
        return true;
    }
    case EM_SETSCROLLPOS: {
        if (const auto* point = reinterpret_cast<const POINT*>(lParam)) {
            Sci(editor, SCI_SETXOFFSET, point->x);
            const sptr_t height = std::max<sptr_t>(1, Sci(editor, SCI_TEXTHEIGHT, 0));
            Sci(editor, SCI_SETFIRSTVISIBLELINE, point->y / height);
        }
        result = 1;
        return true;
    }
    case EM_CHARFROMPOS: {
        const auto* point = reinterpret_cast<const POINTL*>(lParam);
        result = point ? SciU16FromByte(editor, Sci(editor, SCI_POSITIONFROMPOINT, point->x, point->y)) : 0;
        return true;
    }
    case EM_POSFROMCHAR: {
        if (auto* point = reinterpret_cast<POINTL*>(wParam)) {
            const Sci_Position byte = SciByteFromU16(editor, static_cast<LONG>(lParam));
            point->x = static_cast<LONG>(Sci(editor, SCI_POINTXFROMPOSITION, 0, byte));
            point->y = static_cast<LONG>(Sci(editor, SCI_POINTYFROMPOSITION, 0, byte));
        }
        return true;
    }
    case EM_FINDTEXTEXW:
        result = SciFindText(editor, wParam, reinterpret_cast<FINDTEXTEXW*>(lParam));
        return true;
    case EM_FINDTEXTW: {
        auto* find = reinterpret_cast<FINDTEXTW*>(lParam);
        if (!find) { result = -1; return true; }
        FINDTEXTEXW extended{find->chrg, find->lpstrText, {}};
        result = SciFindText(editor, wParam, &extended);
        return true;
    }
    case EM_GETMODIFY:
        result = (Sci(editor, SCI_GETMODIFY) != 0 || state->forcedModified) ? TRUE : FALSE;
        return true;
    case EM_SETMODIFY:
        state->forcedModified = wParam != 0;
        if (!wParam) Sci(editor, SCI_SETSAVEPOINT);
        return true;
    case EM_CANUNDO:
        result = Sci(editor, SCI_CANUNDO);
        return true;
    case EM_CANREDO:
        result = Sci(editor, SCI_CANREDO);
        return true;
    case EM_UNDO:
    case WM_UNDO:
        Sci(editor, SCI_UNDO);
        result = TRUE;
        return true;
    case EM_REDO:
        Sci(editor, SCI_REDO);
        result = TRUE;
        return true;
    case EM_EMPTYUNDOBUFFER:
        Sci(editor, SCI_EMPTYUNDOBUFFER);
        return true;
    case EM_SETUNDOLIMIT:
        result = static_cast<LRESULT>(wParam);  // Scintilla's undo stores only the edits
        return true;
    case EM_SETEVENTMASK:
        result = state->eventMask;
        state->eventMask = lParam;
        Sci(editor, SCI_SETCOMMANDEVENTS, (lParam & ENM_CHANGE) != 0 ? 1 : 0);
        return true;
    case EM_GETEVENTMASK:
        result = state->eventMask;
        return true;
    case EM_GETOLEINTERFACE:
        if (lParam) *reinterpret_cast<void**>(lParam) = nullptr;  // no TOM: callers fall back to EM_* messages
        return true;
    case EM_PASTESPECIAL:
        Sci(editor, SCI_PASTE);
        return true;
    case WM_COPY:
    case WM_CUT: {
        // Scintilla would copy the bare '\r' line ends; other programs expect CR LF.
        const std::wstring text = SciSelectedText(editor);
        if (!text.empty() && SciCopyToClipboard(editor, SciWithCrLf(text)) && message == WM_CUT &&
            !Sci(editor, SCI_GETREADONLY)) {
            Sci(editor, SCI_REPLACESEL, 0, reinterpret_cast<sptr_t>(""));
        }
        return true;
    }
    case EM_GETRECT:
        if (lParam) GetClientRect(editor, reinterpret_cast<RECT*>(lParam));
        return true;
    case EM_HIDESELECTION:
        Sci(editor, SCI_HIDESELECTION, wParam);
        return true;
    case EM_SETREADONLY:
        Sci(editor, SCI_SETREADONLY, wParam);
        result = TRUE;
        return true;
    case EM_GETOPTIONS:
        result = Sci(editor, SCI_GETREADONLY) ? ECO_READONLY : 0;
        return true;
    // RichEdit formatting: Scintilla is styled by ApplyScintillaStyles and friends.
    case EM_SETBKGNDCOLOR:
    case EM_SETCHARFORMAT:
    case EM_GETCHARFORMAT:
    case EM_SETPARAFORMAT:
    case EM_GETPARAFORMAT:
    case EM_SETLANGOPTIONS:
    case EM_GETLANGOPTIONS:
    case EM_SETTARGETDEVICE:
    case EM_SETMARGINS:
    case EM_SETLIMITTEXT:
    case EM_EXLIMITTEXT:
    case EM_SETOPTIONS:
    case EM_AUTOURLDETECT:
    case EM_SETTYPOGRAPHYOPTIONS:
    case EM_SETEDITSTYLE:
    case EM_SETRECT:
    case EM_SETRECTNP:
    case EM_SETOLECALLBACK:
    case EM_SETTEXTMODE:
    case EM_SETZOOM:
        return true;
    default:
        return false;
    }
}

void SciConfigureEditor(HWND editor) {
    Sci(editor, SCI_SETCODEPAGE, SC_CP_UTF8);
    Sci(editor, SCI_SETEOLMODE, SC_EOL_CR);
    Sci(editor, SCI_SETPASTECONVERTENDINGS, 1);
    Sci(editor, SCI_ALLOCATELINECHARACTERINDEX, kSciUtf16);
    Sci(editor, SCI_SETMODEVENTMASK, SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT);
    Sci(editor, SCI_SETCOMMANDEVENTS, 1);
    Sci(editor, SCI_USEPOPUP, SC_POPUP_NEVER);
    Sci(editor, SCI_SETSCROLLWIDTH, 1);
    Sci(editor, SCI_SETSCROLLWIDTHTRACKING, 1);
    Sci(editor, SCI_SETLAYOUTCACHE, SC_CACHE_PAGE);
    Sci(editor, SCI_SETLAYOUTTHREADS, std::clamp<unsigned>(std::thread::hardware_concurrency(), 1u, 8u));
    Sci(editor, SCI_SETIMEINTERACTION, SC_IME_INLINE);
    Sci(editor, SCI_SETTABWIDTH, 4);
    Sci(editor, SCI_SETCARETLINEVISIBLEALWAYS, 1);
    Sci(editor, SCI_SETCARETLINEVISIBLE, 1);
    Sci(editor, SCI_SETWRAPVISUALFLAGS, SC_WRAPVISUALFLAG_NONE);
    Sci(editor, SCI_SETMOUSEWHEELCAPTURES, 0);
    // Margins: 0 line numbers, 1 bookmarks, 2 fold markers. Sized by SciSyncMarginsAndMarkers.
    Sci(editor, SCI_SETMARGINS, 3);
    Sci(editor, SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
    Sci(editor, SCI_SETMARGINMASKN, 0, 0);
    Sci(editor, SCI_SETMARGINTYPEN, 1, SC_MARGIN_SYMBOL);
    Sci(editor, SCI_SETMARGINMASKN, 1, 1 << 1);
    Sci(editor, SCI_SETMARGINTYPEN, 2, SC_MARGIN_SYMBOL);
    Sci(editor, SCI_SETMARGINMASKN, 2, SC_MASK_FOLDERS);
    for (int margin = 0; margin < 3; ++margin) Sci(editor, SCI_SETMARGINSENSITIVEN, margin, 1);
    Sci(editor, SCI_MARKERDEFINE, 1, SC_MARK_BOOKMARK);
    Sci(editor, SCI_MARKERDEFINE, SC_MARKNUM_FOLDER, SC_MARK_ARROW);
    Sci(editor, SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPEN, SC_MARK_ARROWDOWN);
    for (const int marker : {SC_MARKNUM_FOLDEREND, SC_MARKNUM_FOLDEROPENMID, SC_MARKNUM_FOLDERMIDTAIL,
             SC_MARKNUM_FOLDERTAIL, SC_MARKNUM_FOLDERSUB}) {
        Sci(editor, SCI_MARKERDEFINE, marker, SC_MARK_EMPTY);
    }
    Sci(editor, SCI_SETFOLDFLAGS, 0);
    // Keys the program handles itself, or that would surprise (Ctrl+D/L/T/U).
    for (const int key : {'D', 'L', 'T', 'U'}) Sci(editor, SCI_CLEARCMDKEY, key + (SCMOD_CTRL << 16));
    Sci(editor, SCI_CLEARCMDKEY, 'U' + ((SCMOD_CTRL | SCMOD_SHIFT) << 16));
    Sci(editor, SCI_CLEARCMDKEY, 'L' + ((SCMOD_CTRL | SCMOD_SHIFT) << 16));
}

HWND CreateScintillaEditor(HWND parent, HINSTANCE instance) {
    static bool registered = false;
    if (!registered) registered = Scintilla_RegisterClasses(instance) != 0;
    HWND editor = CreateWindowExW(0, L"Scintilla", nullptr,
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | WS_CLIPCHILDREN,
        0, 0, 0, 0, parent, nullptr, instance, nullptr);
    if (!editor) return nullptr;
    SciEditor state;
    state.fn = reinterpret_cast<SciFnDirect>(SendMessageW(editor, SCI_GETDIRECTFUNCTION, 0, 0));
    state.ptr = static_cast<sptr_t>(SendMessageW(editor, SCI_GETDIRECTPOINTER, 0, 0));
    if (!state.fn || !state.ptr) {
        DestroyWindow(editor);
        return nullptr;
    }
    g_sciEditors[editor] = std::move(state);
    SciConfigureEditor(editor);
    return editor;
}

// ---- Large files as bytes ------------------------------------------------------------------
//
// A large UTF-8 file goes into Scintilla as its own bytes, and is saved from
// them: no UTF-16 copy of the whole text is made (that alone was 2 bytes per
// character, twice: 300 MB peaked at 2.4 GB). Large documents also have no
// style bytes (they are never coloured), halving what Scintilla keeps.
constexpr uintmax_t kSciByteLoadBytes = 16ull << 20;

// Reads `path` if it is UTF-8 (BOM or not) without NUL characters, with line
// breaks turned into the document's '\r'. False: not such a file (or unreadable).
bool SciReadUtf8File(const fs::path& path, std::vector<char>& bytes, int& encoding, int& lineEnding) {
    {
        std::ifstream input(path, std::ios::binary);
        if (!input) return false;
        input.seekg(0, std::ios::end);
        const std::streamoff size = input.tellg();
        if (size < 0 || size >= (1ll << 31)) return false;
        input.seekg(0, std::ios::beg);
        bytes.resize(static_cast<size_t>(size));
        if (size > 0 && !input.read(bytes.data(), size)) return false;
    }
    size_t offset = 0;
    if (bytes.size() >= 2) {
        const auto b0 = static_cast<unsigned char>(bytes[0]), b1 = static_cast<unsigned char>(bytes[1]);
        if ((b0 == 0xFF && b1 == 0xFE) || (b0 == 0xFE && b1 == 0xFF)) return false;  // UTF-16
    }
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEF && static_cast<unsigned char>(bytes[1]) == 0xBB &&
        static_cast<unsigned char>(bytes[2]) == 0xBF) {
        offset = 3;
    }
    if (std::memchr(bytes.data(), 0, bytes.size()) != nullptr) return false;  // NUL / UTF-16: the normal path reports it
    if (bytes.size() > offset && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data() + offset,
            static_cast<int>(bytes.size() - offset), nullptr, 0) <= 0) {
        return false;  // ANSI and friends
    }
    encoding = offset == 3 ? 1 : 0;
    lineEnding = -1;
    size_t write = 0;
    for (size_t read = offset; read < bytes.size(); ++read) {
        const char c = bytes[read];
        if (c == '\r') {
            const bool crlf = read + 1 < bytes.size() && bytes[read + 1] == '\n';
            if (lineEnding < 0) lineEnding = crlf ? 0 : 2;
            if (crlf) ++read;
            bytes[write++] = '\r';
        } else if (c == '\n') {
            if (lineEnding < 0) lineEnding = 1;
            bytes[write++] = '\r';
        } else {
            bytes[write++] = c;
        }
    }
    bytes.resize(write);
    return true;
}

// Replaces the editor's document with `bytes` (UTF-8, '\r' breaks), unstyled.
void SciLoadUtf8(HWND editor, std::vector<char>&& bytes) {
    const sptr_t document = Sci(editor, SCI_CREATEDOCUMENT, bytes.size() + 1024, SC_DOCUMENTOPTION_STYLES_NONE);
    Sci(editor, SCI_SETDOCPOINTER, 0, document);
    Sci(editor, SCI_RELEASEDOCUMENT, 0, document);  // the editor holds it now
    // Document-level settings belong to the new document.
    Sci(editor, SCI_SETCODEPAGE, SC_CP_UTF8);
    Sci(editor, SCI_SETEOLMODE, SC_EOL_CR);
    Sci(editor, SCI_ALLOCATELINECHARACTERINDEX, kSciUtf16);
    Sci(editor, SCI_SETUNDOCOLLECTION, 0);
    if (!bytes.empty()) Sci(editor, SCI_APPENDTEXT, bytes.size(), reinterpret_cast<sptr_t>(bytes.data()));
    std::vector<char>().swap(bytes);
    Sci(editor, SCI_SETUNDOCOLLECTION, 1);
    Sci(editor, SCI_EMPTYUNDOBUFFER);
    Sci(editor, SCI_SETSAVEPOINT);
    Sci(editor, SCI_GOTOPOS, 0);
    if (SciEditor* state = SciFind(editor)) {
        state->forcedModified = false;
        state->markedBookmarks.clear();
    }
}

// The document as UTF-8 file bytes: '\r' -> the chosen line ending, optional BOM.
std::string SciEncodeUtf8(HWND editor, int lineEnding, bool bom) {
    const Sci_Position length = Sci(editor, SCI_GETLENGTH);
    const char* text = reinterpret_cast<const char*>(Sci(editor, SCI_GETCHARACTERPOINTER));
    const sptr_t lines = Sci(editor, SCI_GETLINECOUNT);
    std::string bytes;
    bytes.reserve(static_cast<size_t>(length) + (lineEnding == 0 ? static_cast<size_t>(lines) : 0) + 3);
    if (bom) bytes.append("\xEF\xBB\xBF", 3);
    if (!text) return bytes;
    const char* end = text + length;
    for (const char* cursor = text; cursor < end;) {
        const char* brk = static_cast<const char*>(std::memchr(cursor, '\r', static_cast<size_t>(end - cursor)));
        if (!brk) {
            bytes.append(cursor, static_cast<size_t>(end - cursor));
            break;
        }
        bytes.append(cursor, static_cast<size_t>(brk - cursor));
        if (lineEnding == 0) bytes.append("\r\n", 2);
        else bytes.push_back(lineEnding == 1 ? '\n' : '\r');
        cursor = brk + 1;
    }
    return bytes;
}

void ForgetScintillaEditor(HWND editor) {
    g_sciEditors.erase(editor);
}
