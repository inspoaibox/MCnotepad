// Puts an editor where LayoutChildren placed the active one. Hidden editors
// are only sized when shown: resizing a hidden 20 MB document made RichEdit
// lay all of it out again (about a second) on every tab switch and window
// resize.
void PositionEditor(HWND editor) {
    if (!editor) return;
    const RECT& want = g_app.editorRect;
    RECT now{};
    GetWindowRect(editor, &now);
    MapWindowPoints(nullptr, GetParent(editor), reinterpret_cast<POINT*>(&now), 2);
    if (EqualRect(&now, &want)) return;
    MoveWindow(editor, want.left, want.top, want.right - want.left, want.bottom - want.top, TRUE);
}

void LayoutChildren(HWND window) {
    RECT client{};
    GetClientRect(window, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    const int menuHeight = Scale(kMenuBarHeight);
    const int toolbarHeight = Scale(kToolbarHeight);
    const int tabHeight = Scale(kTabHeight);
    const int statusHeight = Scale(kStatusHeight);
    const int tabY = menuHeight + toolbarHeight;
    const int contentY = tabY + tabHeight;
    const int areaHeight = std::max(0, height - contentY - statusHeight);
    // The find-in-files panel takes the bottom of the content area, leaving
    // the editor at least a few lines.
    const int panelHeight = g_app.searchPanel && g_app.searchPanelVisible
        ? std::clamp(g_app.searchPanelHeight, std::min(Scale(160), areaHeight), std::max(0, areaHeight - Scale(120))) : 0;
    const int contentHeight = areaHeight - panelHeight;
    if (g_app.searchPanel) {
        MoveWindow(g_app.searchPanel, 0, contentY + contentHeight, width, panelHeight, TRUE);
        ShowWindow(g_app.searchPanel, panelHeight > 0 ? SW_SHOW : SW_HIDE);
    }
    const int toolboxWidth = g_app.toolboxVisible && g_app.toolboxPanel ? std::min(Scale(g_app.toolboxWidth), std::max(0, width - Scale(320))) : 0;
    if (g_app.toolboxPanel) MoveWindow(g_app.toolboxPanel, width - toolboxWidth, contentY, toolboxWidth, contentHeight, TRUE);
    // File tree: the left of the content area.
    const int left = g_app.fileTreeVisible && g_app.fileTreePanel
        ? std::min(Scale(g_app.fileTreeWidth), std::max(0, width - toolboxWidth - Scale(240))) : 0;
    if (g_app.fileTreePanel) MoveWindow(g_app.fileTreePanel, 0, contentY, left, contentHeight, TRUE);
    int editorWidth = width - toolboxWidth - left;
    // Live preview: to the right of the editor, left of the toolbox.
    if (HWND pane = PreviewPaneWindow()) {
        const int previewWidth = g_app.previewVisible ? std::max(Scale(160), editorWidth * (100 - g_app.previewEditorPercent) / 100) : 0;
        if (g_app.previewVisible) editorWidth = std::max(Scale(160), editorWidth - previewWidth);
        MoveWindow(pane, left + editorWidth, contentY, g_app.previewVisible ? width - toolboxWidth - left - editorWidth : 0, contentHeight, TRUE);
    }
    HWND activeEditor = (g_app.activeIndex >= 0 && g_app.activeIndex < static_cast<int>(g_app.documents.size()))
        ? g_app.documents[static_cast<size_t>(g_app.activeIndex)].editor : nullptr;
    g_app.gutterWidth = GutterWidthFor(activeEditor);
    const bool scintilla = IsScintillaEditor(activeEditor) || (activeEditor == nullptr);
    const int gutterWidth = g_app.showLineNumbers && !scintilla ? g_app.gutterWidth : 0;

    if (g_app.menuBar) MoveWindow(g_app.menuBar, 0, 0, width, menuHeight, TRUE);
    if (g_app.toolbar) MoveWindow(g_app.toolbar, 0, menuHeight, width, toolbarHeight, TRUE);
    if (g_app.tabs) MoveWindow(g_app.tabs, 0, tabY, width, tabHeight, TRUE);
    if (g_app.gutter) {
        MoveWindow(g_app.gutter, left, contentY, gutterWidth, contentHeight, TRUE);
        ShowWindow(g_app.gutter, g_app.showLineNumbers && !scintilla ? SW_SHOW : SW_HIDE);
    }
    const int inset = scintilla ? std::min(Scale(g_app.topSpacingPixels), std::max(0, contentHeight - Scale(40))) : 0;
    g_app.editorRect = RECT{left + gutterWidth, contentY + inset, left + gutterWidth + std::max(0, editorWidth - gutterWidth), contentY + contentHeight};
    g_app.editorInset = RECT{left + gutterWidth, contentY, g_app.editorRect.right, contentY + inset};
    if (inset > 0) InvalidateRect(window, &g_app.editorInset, TRUE);
    g_app.editorRect = SplitLayout(g_app.editorRect);  // with a split, the active editor's pane
    PositionEditor(activeEditor);
    MoveWindow(g_app.statusBar, 0, std::max(0, height - statusHeight), width, statusHeight, TRUE);
    UpdateStatusBar();
    RefreshGutter();
}

void SelectTab(int index) {
    if (index < 0 || index >= static_cast<int>(g_app.documents.size())) {
        return;
    }

    // Split view with two tabs: selecting the tab in the other pane only swaps
    // which of the two is active; both stay where they are.
    const bool hadActive = g_app.activeIndex >= 0 && g_app.activeIndex < static_cast<int>(g_app.documents.size());
    const bool splitSwap = SplitSwapOnSelect(hadActive ? g_app.documents[static_cast<size_t>(g_app.activeIndex)].editor : nullptr,
        g_app.documents[static_cast<size_t>(index)].editor);
    // One file in both panes: the other pane keeps it, the new tab takes this one.
    const bool splitKeep = !splitSwap && hadActive && SplitKeepPrevious(
        g_app.documents[static_cast<size_t>(g_app.activeIndex)].editor, g_app.documents[static_cast<size_t>(index)].editor);
    if (hadActive) {
        CaptureEditorState(g_app.documents[static_cast<size_t>(g_app.activeIndex)]);
        if (!splitSwap && !splitKeep) ShowWindow(g_app.documents[static_cast<size_t>(g_app.activeIndex)].editor, SW_HIDE);
    }

    g_app.activeIndex = index;
    TabDocument& document = g_app.documents[static_cast<size_t>(index)];
    if (document.deferredLoad) {
        // At startup the window is not shown yet: show it first, then load.
        if (IsWindowVisible(g_app.window)) LoadDeferredDocument(document);
        else PostMessageW(g_app.window, kMessageLoadDeferred, 0, 0);
    }
    // Lay out for this document's line-number width before placing it, so its
    // editor is resized at most once (each resize lays a large document out again).
    if (splitSwap || splitKeep || (g_app.showLineNumbers && GutterWidthFor(document.editor) != g_app.gutterWidth)) LayoutChildren(g_app.window);
    else PositionEditor(document.editor);
    ShowWindow(document.editor, SW_SHOW);
    SetFocus(document.editor);
    if (!splitSwap) RestoreEditorState(document);  // a visible pane keeps its caret and scroll position
    SyntaxColorVisible(document);
    ApplyCurrentLineHighlight(document);
    ApplyBracketMatchHighlight(document, true);
    EnsureTabVisible(index);
    InvalidateToolbar();
    if (g_app.showLineNumbers && GutterWidthFor(document.editor) != g_app.gutterWidth) LayoutChildren(g_app.window);
    g_app.stateDirty = true;
    UpdateWindowTitle();
    UpdatePreviewForActiveTab();
    SplitSyncMirror();
    FileTreeRevealActive();
}

void SelectAdjacentTab(int delta) {
    const int count = static_cast<int>(g_app.documents.size());
    if (count <= 1 || g_app.activeIndex < 0) return;
    int next = (g_app.activeIndex + delta) % count;
    if (next < 0) next += count;
    SelectTab(next);
}

void MarkRecoveryDirty(int index) {
    if (index < 0 || index >= static_cast<int>(g_app.documents.size())) {
        return;
    }
    g_app.documents[static_cast<size_t>(index)].recoveryDirty = true;
    g_app.documents[static_cast<size_t>(index)].lastEditTick = GetTickCount64();
    g_app.stateDirty = true;
}

// Recovery snapshots of large documents are written by one background
// thread: encoding and writing 20 MB took 70-160 ms of the window's time
// every two seconds while typing. Only the copy of the text is taken on the
// window's thread. One pending write per snapshot; the newest text wins.
struct RecoveryWriter {
    std::mutex mutex;
    std::condition_variable wake;
    std::condition_variable idle;
    struct Pending {
        fs::path path;
        std::wstring text;   // encoded on the writer thread
        std::string bytes;   // or already encoded (large Scintilla documents)
        bool encoded = false;
    };
    std::deque<Pending> queue;
    fs::path writing;  // empty when idle
    std::vector<fs::path> failed;
    bool started = false;
};
RecoveryWriter& g_recoveryWriter = *new RecoveryWriter;  // never destroyed: the thread may outlive main

void RecoveryWriterThread() {
    RecoveryWriter& writer = g_recoveryWriter;
    std::unique_lock<std::mutex> lock(writer.mutex);
    for (;;) {
        writer.wake.wait(lock, [&] { return !writer.queue.empty(); });
        RecoveryWriter::Pending pending = std::move(writer.queue.front());
        writer.queue.pop_front();
        const fs::path path = pending.path;
        writer.writing = path;
        lock.unlock();
        const bool written = pending.encoded ? WriteDataFile(path, pending.bytes) : WriteTextFile(path, pending.text, 1, 0, true);
        pending = {};
        lock.lock();
        if (!written) writer.failed.push_back(path);
        writer.writing.clear();
        if (writer.queue.empty()) writer.idle.notify_all();
    }
}

void QueueRecoveryWrite(RecoveryWriter::Pending&& item) {
    RecoveryWriter& writer = g_recoveryWriter;
    std::lock_guard<std::mutex> lock(writer.mutex);
    if (!writer.started) {
        std::thread(RecoveryWriterThread).detach();
        writer.started = true;
    }
    for (auto& pending : writer.queue) {
        if (pending.path == item.path) {
            pending = std::move(item);
            return;
        }
    }
    writer.queue.push_back(std::move(item));
    writer.wake.notify_one();
}

void QueueRecoveryWrite(const fs::path& path, std::wstring&& text) {
    RecoveryWriter::Pending item;
    item.path = path;
    item.text = std::move(text);
    QueueRecoveryWrite(std::move(item));
}

// Waits for queued writes, so a synchronous snapshot or a deletion that
// follows is not overtaken by an older background write.
void FlushRecoveryWrites() {
    RecoveryWriter& writer = g_recoveryWriter;
    std::unique_lock<std::mutex> lock(writer.mutex);
    writer.idle.wait(lock, [&] { return writer.queue.empty() && writer.writing.empty(); });
}

// Drops a pending write (the tab is closing) and waits out one in progress.
void CancelRecoveryWrite(const fs::path& path) {
    RecoveryWriter& writer = g_recoveryWriter;
    std::unique_lock<std::mutex> lock(writer.mutex);
    writer.queue.erase(std::remove_if(writer.queue.begin(), writer.queue.end(),
        [&](const auto& pending) { return pending.path == path; }), writer.queue.end());
    while (writer.writing == path) {
        lock.unlock();
        Sleep(5);
        lock.lock();
    }
}

std::vector<fs::path> TakeFailedRecoveryWrites() {
    std::lock_guard<std::mutex> lock(g_recoveryWriter.mutex);
    std::vector<fs::path> failed;
    failed.swap(g_recoveryWriter.failed);
    return failed;
}

constexpr LONG kBackgroundSnapshotChars = 1 << 20;

// `background`: the autosave timer. A large document is then written on the
// writer thread, and only once typing has paused for a few seconds (or at
// least every 30 s). Explicit snapshots (exit, errors) are always immediate.
bool SaveDocumentRecovery(TabDocument& document, bool background = false) {
    if (document.deferredLoad) {
        document.recoveryDirty = false;  // not read yet: its file or snapshot is still the text
        return true;
    }
    if (!document.recoveryDirty) {
        return true;
    }

    const bool large = EditorTextLength(document.editor) >= kBackgroundSnapshotChars;
    if (background && large) {
        const ULONGLONG now = GetTickCount64();
        if (now - document.lastEditTick < 3000 && now - document.lastSnapshotTick < 30000) return true;  // still dirty
        // Snapshots always use UTF-8 BOM + CRLF (WriteTextFile converts the \r breaks).
        if (IsScintillaEditor(document.editor)) {
            RecoveryWriter::Pending item;
            item.path = document.snapshotPath;
            item.bytes = SciEncodeUtf8(document.editor, 0, true);
            item.encoded = true;
            QueueRecoveryWrite(std::move(item));
        } else {
            QueueRecoveryWrite(document.snapshotPath, GetEditorRawText(document.editor));
        }
        document.lastSnapshotTick = now;
        document.recoveryDirty = false;
        return true;
    }

    // Snapshots always use UTF-8 BOM + CRLF so recovery never depends on the
    // user's chosen save encoding (ANSI would silently drop characters).
    if (large && IsScintillaEditor(document.editor)) {
        if (!WriteDataFile(document.snapshotPath, SciEncodeUtf8(document.editor, 0, true))) return false;
        document.lastSnapshotTick = GetTickCount64();
        document.recoveryDirty = false;
        return true;
    }
    const std::wstring text = large ? GetEditorRawText(document.editor) : GetWindowTextValue(document.editor);
    if (!WriteTextFile(document.snapshotPath, text, 1, 0, true)) {
        return false;
    }

    document.lastSnapshotTick = GetTickCount64();
    document.recoveryDirty = false;
    return true;
}

bool SaveSessionFile() {
    std::ostringstream output;
    output << "MCSESSION\t1\n";
    output << "ACTIVE\t" << g_app.activeIndex << "\n";
    output << "THEME\t" << static_cast<int>(g_app.theme) << "\n";
    output << "LINE_SPACING\t" << g_app.lineSpacingPercent << "\n";
    output << "TOP_SPACING\t" << g_app.topSpacingPixels << "\n";
    output << "DEFAULT_FONT_SIZE\t" << g_app.defaultFontSize << "\n";
    output << "PREVIEW\t" << (g_app.previewAutoOpen ? 1 : 0) << '\t' << g_app.previewEditorPercent << "\n";
    output << "OPTIONS\t" << (g_app.showLineNumbers ? 1 : 0) << '\t'
           << (g_app.wordWrap ? 1 : 0) << '\t'
           << (g_app.sidebarVisible ? 1 : 0) << '\t'
           << g_app.fontSize << '\t'
           << HexEncode(WideToUtf8(g_app.fontFamily)) << '\t'
           << g_app.languageIndex << '\t'
           << g_app.encodingIndex << '\t'
           << g_app.lineEndingIndex << '\t'
           << (g_app.showWhitespace ? 1 : 0) << '\t'
           << (g_app.showIndentGuides ? 1 : 0) << "\n";
    output << "COMPLETION\t" << (g_app.autoComplete ? 1 : 0) << "\n";
    output << "FILETREE\t" << (g_app.fileTreeVisible ? 1 : 0) << '\t' << g_app.fileTreeWidth << '\t' << HexEncode(WideToUtf8(g_app.fileTreeRoot)) << "\n";
    output << "SPLIT\t" << g_split.percent << "\n";
    output << "TOOLBOX\t" << (g_app.toolboxVisible ? 1 : 0) << '\t' << g_app.toolboxWidth << '\t' << g_app.toolboxMask << '\t' << g_app.toolboxTool << "\t3\n";
    if (!g_app.recentSymbols.empty()) output << "RECENT_SYMBOLS\t" << HexEncode(WideToUtf8(g_app.recentSymbols)) << "\n";
    output << "PREFERENCES\t" << (g_app.launchAtStartup ? 1 : 0) << '\t'
           << static_cast<int>(g_app.closeBehavior) << '\t'
           << (g_app.previewTextTools ? 1 : 0) << '\t'
           << g_app.toolOutputMode << '\t'
           << static_cast<int>(g_app.windowCloseBehavior) << '\t'
           << (g_app.minimizeToTray ? 1 : 0) << '\t'
           << (g_app.showTrayIcon ? 1 : 0) << "\n";
    SaveShortcutBindings(output);

    // rcNormalPosition is the restored size even while maximized/minimized.
    WINDOWPLACEMENT placement{};
    placement.length = sizeof(placement);
    GetWindowPlacement(g_app.window, &placement);
    const RECT& windowRect = placement.rcNormalPosition;
    output << "WINDOW\t" << windowRect.left << '\t' << windowRect.top << '\t'
           << windowRect.right - windowRect.left << '\t'
           << windowRect.bottom - windowRect.top << '\t'
           << (IsZoomed(g_app.window) ? 1 : 0) << "\n";

    for (size_t index = 0; index < g_app.documents.size(); ++index) {
        TabDocument& document = g_app.documents[index];
        CaptureEditorState(document);
        output << "TAB\t" << index << '\t'
               << HexEncode(WideToUtf8(document.path)) << '\t'
               << HexEncode(WideToUtf8(document.title)) << '\t'
               << HexEncode(WideToUtf8(document.snapshotPath.wstring())) << '\t'
               << document.caret << '\t'
               << document.anchor << '\t'
               << document.firstVisibleLine << '\t'
               << document.horizontalScroll << '\t'
               << (document.modified ? 1 : 0) << '\t'
               << (document.untitled ? 1 : 0) << '\t'
               << document.fileTimestamp << '\t'
               << document.encoding << '\t'
               << document.lineEnding << '\t'
               << document.language << '\t';
        for (size_t bookmark = 0; bookmark < document.bookmarks.size(); ++bookmark) {
            if (bookmark != 0) output << ',';
            output << document.bookmarks[bookmark];
        }
        output << '\t' << (document.pinned ? 1 : 0) << '\t' << (document.previewOpen ? 1 : 0) << '\n';
    }

    return WriteDataFile(g_app.sessionPath, output.str());
}

bool PersistAll(bool forceSnapshots);

int g_unexpectedExceptions = 0;

void ReportUnexpectedException(const char* what) {
    ++g_unexpectedExceptions;
    if (!g_app.window) return;  // self-test: no session to save, nobody to tell
    static bool reporting = false;
    if (reporting) return;  // the message box pumps messages; don't stack reports
    reporting = true;
    bool saved = false;
    try {
        saved = PersistAll(true);
    } catch (...) {
    }
    std::wstring detail = what ? Utf8ToWide(what) : std::wstring(L"未知错误");
    std::wstring message = L"刚才的操作出现了意外错误，已中止（程序没有退出）。\n\n错误信息：" + detail + L"\n\n" +
        (saved ? L"所有标签的内容已写入恢复快照。" : L"恢复快照写入失败，请尽快保存重要内容。");
    MessageBoxW(g_app.window, message.c_str(), kWindowTitle, MB_ICONERROR);
    reporting = false;
}

bool PersistAll(bool forceSnapshots) {
    bool success = true;
    // A background snapshot that failed is taken again.
    for (const fs::path& failed : TakeFailedRecoveryWrites()) {
        for (TabDocument& document : g_app.documents) {
            if (document.snapshotPath == failed) document.recoveryDirty = true;
        }
    }
    if (forceSnapshots) {
        FlushRecoveryWrites();  // an older background write must not land after these
        for (TabDocument& document : g_app.documents) {
            document.recoveryDirty = true;
        }
    }

    bool waiting = false;
    for (TabDocument& document : g_app.documents) {
        success = SaveDocumentRecovery(document, !forceSnapshots) && success;
        waiting = waiting || document.recoveryDirty;
    }
    success = SaveSessionFile() && success;
    if (forceSnapshots) {
        FlushRecoveryWrites();
        if (!TakeFailedRecoveryWrites().empty()) success = false;
    }
    if (success && !waiting) {
        g_app.stateDirty = false;  // a large document waiting for a pause keeps the timer coming back
    }
    return success;
}

bool CreateRunningMarker() {
    return WriteDataFile(g_app.runningMarkerPath, "MCnotepad running\n");
}

void RemoveRunningMarker() {
    std::error_code error;
    fs::remove(g_app.runningMarkerPath, error);
}

// delta 0 resets to the default size from Settings.
void ChangeEditorFontSize(int delta) {
    const int next = delta == 0 ? g_app.defaultFontSize : std::clamp(g_app.fontSize + delta, 8, 48);
    // Ctrl+0 is also a recovery action: even when the stored size is already
    // 13, reapply the font and layout so a stale RichEdit zoom/viewport state
    // cannot leave the editor looking partially scaled after taskbar restore.
    const bool needsRefresh = next != g_app.fontSize || delta == 0;
    if (!needsRefresh) return;
    g_app.fontSize = next;
    CreateUiFonts();
    ApplyEditorFont();
    if (g_app.window) LayoutChildren(g_app.window);
    RefreshGutter();
    g_app.stateDirty = true;
    ShowNotice(L"编辑器字号 " + std::to_wstring(g_app.fontSize) +
        (g_app.fontSize == g_app.defaultFontSize ? L"（默认）" : L"（默认 " + std::to_wstring(g_app.defaultFontSize) + L"，Ctrl+0 恢复）"));
}

bool TryAutoCloseCharacter(HWND editor, wchar_t character) {
    wchar_t closing = 0;
    switch (character) {
    case L'(': closing = L')'; break;
    case L'[': closing = L']'; break;
    case L'{': closing = L'}'; break;
    case L'"': closing = L'"'; break;
    case L'\'': closing = L'\''; break;
    default: return false;
    }
    CHARRANGE selection{};
    SendMessageW(editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
    // Only the character after the caret and the selection are needed; never
    // copy the whole document for one keystroke.
    const std::wstring after = EditorTextRange(editor, selection.cpMax, selection.cpMax + 1);
    if (selection.cpMin == selection.cpMax && !after.empty() &&
        after[0] == closing && character != L'(' && character != L'[' && character != L'{') {
        SendMessageW(editor, EM_SETSEL, selection.cpMin + 1, selection.cpMin + 1);
        return true;
    }
    const std::wstring selected = EditorTextRange(editor, selection.cpMin, selection.cpMax);
    const std::wstring replacement = std::wstring(1, character) + selected + std::wstring(1, closing);
    const LONG start = selection.cpMin;
    SendMessageW(editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(replacement.c_str()));
    const LONG innerStart = start + 1;
    const LONG innerEnd = innerStart + static_cast<LONG>(selected.size());
    SendMessageW(editor, EM_SETSEL, innerStart, innerEnd);
    return true;
}

std::wstring SmartIndentForEnter(HWND editor) {
    if (!editor) return {};
    CHARRANGE selection{};
    SendMessageW(editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
    if (selection.cpMin != selection.cpMax) return {};
    const LONG caret = std::max(0L, selection.cpMin);
    const LRESULT lineNumber = SendMessageW(editor, EM_EXLINEFROMCHAR, 0, caret);
    const LONG lineStart = lineNumber >= 0
        ? static_cast<LONG>(SendMessageW(editor, EM_LINEINDEX, lineNumber, 0)) : 0;
    if (lineStart < 0 || lineStart > caret) return {};

    // Just this line up to the caret, and the character after it.
    std::wstring linePrefix = EditorTextRange(editor, lineStart, caret);
    const std::wstring nextText = EditorTextRange(editor, caret, caret + 1);
    size_t firstCode = 0;
    while (firstCode < linePrefix.size() && (linePrefix[firstCode] == L' ' || linePrefix[firstCode] == L'\t')) ++firstCode;
    std::wstring indent = linePrefix.substr(0, firstCode);

    size_t lastCode = linePrefix.size();
    while (lastCode > firstCode && iswspace(linePrefix[lastCode - 1])) --lastCode;
    const wchar_t previous = lastCode > firstCode ? linePrefix[lastCode - 1] : 0;
    const wchar_t next = nextText.empty() ? 0 : nextText[0];
    const bool opensBlock = previous == L'{' || previous == L'[' || previous == L'(';
    const bool closesBlock = next == L'}' || next == L']' || next == L')';
    if (closesBlock && lastCode == firstCode && indent.size() >= 4) indent.resize(indent.size() - 4);
    if (opensBlock) indent += L"    ";
    return L"\r" + indent;
}

bool HandleSmartIndentEnter(HWND editor) {
    if (!editor) return false;
    CHARRANGE selection{};
    SendMessageW(editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
    if (selection.cpMin != selection.cpMax) return false;
    const std::wstring insertion = SmartIndentForEnter(editor);
    if (insertion.empty()) return false;
    SendMessageW(editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(insertion.c_str()));
    return true;
}

void DrawEditorGuides(HWND editor) {
    if (!editor || (!g_app.showWhitespace && !g_app.showIndentGuides)) return;
    RECT client{};
    GetClientRect(editor, &client);
    HDC dc = GetDC(editor);
    if (!dc) return;
    HFONT font = reinterpret_cast<HFONT>(SendMessageW(editor, WM_GETFONT, 0, 0));
    HGDIOBJ previousFont = font ? SelectObject(dc, font) : nullptr;
    TEXTMETRICW metrics{};
    GetTextMetricsW(dc, &metrics);
    const int lineHeight = std::max(1, static_cast<int>(metrics.tmHeight));
    const int charWidth = std::max(1, static_cast<int>(metrics.tmAveCharWidth));
    const COLORREF guideColor = Blend(EditorBackground(), CurrentPalette().accent, g_app.darkTheme ? 28 : 20);
    HPEN guidePen = CreatePen(PS_DOT, 1, guideColor);
    HPEN oldPen = static_cast<HPEN>(SelectObject(dc, guidePen));
    SetBkMode(dc, TRANSPARENT);
    const int firstLine = std::max(0, static_cast<int>(SendMessageW(editor, EM_GETFIRSTVISIBLELINE, 0, 0)));
    const int lineCount = static_cast<int>(SendMessageW(editor, EM_GETLINECOUNT, 0, 0));
    const int visibleLines = client.bottom / lineHeight + 3;
    for (int line = firstLine; line < lineCount && line < firstLine + visibleLines; ++line) {
        const LONG start = static_cast<LONG>(SendMessageW(editor, EM_LINEINDEX, line, 0));
        if (start < 0) continue;
        POINT origin{};
        SendMessageW(editor, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&origin), start);
        if (origin.y + lineHeight < 0 || origin.y > client.bottom) continue;
        wchar_t buffer[4096]{};
        *reinterpret_cast<WORD*>(buffer) = static_cast<WORD>(std::size(buffer) - 1);
        const LRESULT copied = SendMessageW(editor, EM_GETLINE, line, reinterpret_cast<LPARAM>(buffer));
        const int length = std::max(0, static_cast<int>(copied));
        int column = 0;
        int leading = 0;
        for (int index = 0; index < length; ++index) {
            const wchar_t character = buffer[index];
            if (character == L'\t') {
                column = (column / 4 + 1) * 4;
                ++leading;
            } else if (character == L' ') {
                ++column;
                ++leading;
            } else {
                break;
            }
        }
        if (g_app.showIndentGuides && leading > 0) {
            for (int guide = 4; guide <= column; guide += 4) {
                const int x = origin.x + guide * charWidth;
                MoveToEx(dc, x, origin.y, nullptr);
                LineTo(dc, x, origin.y + lineHeight);
            }
        }
        if (g_app.showWhitespace) {
            int visualColumn = 0;
            for (int index = 0; index < length; ++index) {
                const wchar_t character = buffer[index];
                POINT position{};
                SendMessageW(editor, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&position), start + index);
                if (character == L' ') {
                    const int x = position.x + charWidth / 2;
                    const int y = origin.y + lineHeight / 2;
                    Ellipse(dc, x - 1, y - 1, x + 2, y + 2);
                    ++visualColumn;
                } else if (character == L'\t') {
                    const int nextColumn = (visualColumn / 4 + 1) * 4;
                    const int x = position.x + 2;
                    const int y = origin.y + lineHeight / 2;
                    MoveToEx(dc, x, y, nullptr);
                    LineTo(dc, origin.x + nextColumn * charWidth - 3, y);
                    ++visualColumn;
                    visualColumn = nextColumn;
                } else {
                    ++visualColumn;
                }
            }
        }
    }
    SelectObject(dc, oldPen);
    DeleteObject(guidePen);
    if (previousFont) SelectObject(dc, previousFont);
    ReleaseDC(editor, dc);
}

LRESULT CALLBACK EditorProc(HWND editor, UINT message, WPARAM wParam, LPARAM lParam) {
    const auto oldIt = g_editorProcs.find(editor);
    const WNDPROC oldProc = oldIt != g_editorProcs.end() ? oldIt->second : nullptr;
    if (message == WM_SETFOCUS && g_split.mirror && editor != g_split.mirror) g_split.mirrorFocused = false;
    if (message == WM_SETFOCUS && editor == g_split.other) PostMessageW(g_app.window, kMessageSplitFocus, 0, reinterpret_cast<LPARAM>(editor));
    // The completion list and snippet placeholders take Tab, Enter, Esc and the arrows first.
    if (message == WM_KEYDOWN || message == WM_CHAR) {
        const int completion = CompletionHandleKey(editor, message, wParam);
        if (completion == 1) return 0;
        if (completion == 2 && oldProc) return CallWindowProcW(oldProc, editor, message, wParam, lParam);
    }
    if (message != WM_PASTE) {
        LRESULT answered = 0;
        if (SciHandleRichEditMessage(editor, message, wParam, lParam, answered)) return answered;
    }

    if (message == WM_IME_STARTCOMPOSITION) {
        g_imeComposingEditors.insert(editor);
        // RichEdit owns the IME composition range.  Defer our TOM-based
        // syntax/brace formatting until the IME commits, otherwise changing
        // character formats during composition makes the candidate window
        // flash and can move the caret away from the composition string.
        if (g_app.window) KillTimer(g_app.window, kTimerHighlight);
    }

    // This is a plain-text editor: every paste (menu, Ctrl+V, Shift+Insert)
    // takes only the clipboard's Unicode text, never rich formatting or images.
    if (message == WM_CONTEXTMENU) {
        ShowEditorContextMenu(editor, POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
        return 0;
    }
    if (message == WM_PASTE) {
        if (PasteLargeClipboardText(editor)) return 0;
        SendMessageW(editor, EM_PASTESPECIAL, CF_UNICODETEXT, 0);
        return 0;
    }
    if (message == WM_KEYDOWN && wParam == VK_INSERT && (GetKeyState(VK_SHIFT) & 0x8000) != 0 &&
        (GetKeyState(VK_CONTROL) & 0x8000) == 0) {
        SendMessageW(editor, WM_PASTE, 0, 0);
        return 0;
    }

    if (message == WM_KEYDOWN && (GetKeyState(VK_CONTROL) & 0x8000) != 0 &&
        (GetKeyState(VK_MENU) & 0x8000) != 0 && wParam == VK_DOWN) {
        AddNextLineCaret();
        return 0;
    }

    // Handle Enter before RichEdit's default key processing.  RichEdit may
    // insert a paragraph while processing WM_KEYDOWN and then receive WM_CHAR
    // as well; doing smart-indent from WM_CHAR can therefore create a blank
    // line.  A multi-caret edit still uses the normal WM_CHAR replacement path.
    if (message == WM_KEYDOWN && wParam == VK_RETURN &&
        (GetKeyState(VK_CONTROL) & 0x8000) == 0 &&
        (GetKeyState(VK_MENU) & 0x8000) == 0) {
        bool hasMultiCaret = false;
        for (const TabDocument& document : g_app.documents) {
            if (document.editor == editor) {
                hasMultiCaret = !document.multiCarets.empty();
                break;
            }
        }
        if (!hasMultiCaret && HandleSmartIndentEnter(editor)) {
            RecordMacroText(L"\r");
            return 0;
        }
        // Scintilla with several carets: the WM_CHAR below types the break at each.
        if (hasMultiCaret && IsScintillaEditor(editor)) return 0;
    }
    // Scintilla never saw a WM_KEYDOWN that was handled above, and then inserts
    // the WM_CHAR '\r' that follows as a second line break (it does so for
    // control characters whenever the last key down was not its own).
    // Enter is always done on key down, so that character is dropped.
    if (message == WM_CHAR && (wParam == L'\r' || wParam == L'\n') && IsScintillaEditor(editor)) {
        bool hasMultiCaret = false;
        for (const TabDocument& document : g_app.documents) {
            if (document.editor == editor) hasMultiCaret = !document.multiCarets.empty();
        }
        if (!hasMultiCaret) return 0;
    }
    if (message == WM_KEYDOWN && (wParam == VK_BACK || wParam == VK_DELETE) &&
        ApplyMultiCaretBackspace(editor, wParam == VK_DELETE)) {
        return 0;
    }

    if (message == WM_CHAR && (GetKeyState(VK_CONTROL) & 0x8000) == 0 &&
        (GetKeyState(VK_MENU) & 0x8000) == 0 &&
        (wParam >= 0x20 || wParam == L'\r' || wParam == L'\t')) {
        const std::wstring typed(1, static_cast<wchar_t>(wParam));
        if (ApplyMultiCaretReplacement(editor, typed)) {
            RecordMacroText(typed);
            return 0;
        }
        RecordMacroText(typed);
    }

    if (message == WM_KEYDOWN && (GetKeyState(VK_CONTROL) & 0x8000) != 0 &&
        (GetKeyState(VK_MENU) & 0x8000) == 0) {
        if (wParam == VK_F2) {
            SendMessageW(g_app.window, WM_COMMAND, kIdViewToggleBookmark, 0);
            return 0;
        }
        // Ctrl+= / Ctrl+- / Ctrl+0 are app shortcuts (they work wherever the
        // focus is); the numeric keypad keys are handled here as well.
        if (wParam == VK_ADD) {
            ChangeEditorFontSize(1);
            return 0;
        }
        if (wParam == VK_SUBTRACT) {
            ChangeEditorFontSize(-1);
            return 0;
        }
        if (wParam == VK_NUMPAD0) {
            ChangeEditorFontSize(0);
            return 0;
        }
        switch (static_cast<UINT>(wParam)) {
        case 'A':
            SendMessageW(editor, EM_SETSEL, 0, -1);
            return 0;
        case 'C':
            SendMessageW(editor, WM_COPY, 0, 0);
            return 0;
        case 'V':
            SendMessageW(editor, WM_PASTE, 0, 0);
            return 0;
        case 'X':
            SendMessageW(editor, WM_CUT, 0, 0);
            return 0;
        case 'Z':
            SendMessageW(editor, WM_UNDO, 0, 0);
            return 0;
        case 'Y':
            SendMessageW(editor, EM_REDO, 0, 0);
            return 0;
        default:
            break;
        }
    }

    if (message == WM_KEYDOWN && wParam == VK_F4) {
        if ((GetKeyState(VK_SHIFT) & 0x8000) != 0) {
            SendMessageW(g_app.window, WM_COMMAND, kIdViewPreviousBookmark, 0);
            return 0;
        }
        SendMessageW(g_app.window, WM_COMMAND, kIdViewNextBookmark, 0);
        return 0;
    }

    if (message == WM_MOUSEWHEEL && (GET_KEYSTATE_WPARAM(wParam) & MK_CONTROL) != 0) {
        const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        if (delta != 0) {
            ChangeEditorFontSize(delta > 0 ? 1 : -1);
        }
        return 0;
    }

    if (message == WM_CHAR && (GetKeyState(VK_CONTROL) & 0x8000) == 0 &&
        (GetKeyState(VK_MENU) & 0x8000) == 0 && TryAutoCloseCharacter(editor, static_cast<wchar_t>(wParam))) {
        return 0;
    }

    const LRESULT result = oldProc != nullptr
        ? CallWindowProcW(oldProc, editor, message, wParam, lParam)
        : DefWindowProcW(editor, message, wParam, lParam);
    if (message == WM_NCDESTROY) {
        g_editorProcs.erase(editor);
        g_imeComposingEditors.erase(editor);
        ForgetScintillaEditor(editor);
    } else if (message == WM_MOUSEWHEEL || message == WM_KEYDOWN || message == WM_VSCROLL) {
        // EN_VSCROLL is not sent for wheel or keyboard scrolling.
        for (TabDocument& document : g_app.documents) {
            if (document.editor == editor) {
                const int visibleLine = static_cast<int>(SendMessageW(
                    editor, EM_GETFIRSTVISIBLELINE, 0, 0));
                if (document.firstVisibleLine != visibleLine) {
                    document.firstVisibleLine = visibleLine;
                    g_app.stateDirty = true;
                }
                break;
            }
        }
        RefreshGutter();
        SyntaxOnViewChanged(editor);
    } else if (message == WM_SIZE || message == WM_SHOWWINDOW) {
        UpdateHorizontalScrollbar(editor);
        if (message == WM_SIZE) {
            ApplyEditorTopInset(editor);  // no-op once set; needed after the editor first gets a size
            SyntaxOnViewChanged(editor);
        }
    }
    if (message == WM_LBUTTONUP) {
        for (TabDocument& document : g_app.documents) {
            if (document.editor == editor) {
                ApplyCurrentLineHighlight(document);
                ApplyBracketMatchHighlight(document);
                break;
            }
        }
    }
    if (message == WM_IME_ENDCOMPOSITION) {
        g_imeComposingEditors.erase(editor);
        // Let the IME commit its result and restore the caret first, then
        // repaint the visual helpers once after composition has ended.
        for (TabDocument& document : g_app.documents) {
            if (document.editor == editor) {
                ApplyCurrentLineHighlight(document);
                ApplyBracketMatchHighlight(document);
                break;
            }
        }
        if (g_app.window) SetTimer(g_app.window, kTimerHighlight, kHighlightDelayMs, nullptr);
    }
    if (message == WM_PAINT) {
        if (!IsScintillaEditor(editor)) DrawEditorGuides(editor);  // Scintilla draws whitespace and guides
        DrawMultiCaretOverlay(editor);
    }
    return result;
}

void AddTabToControl(const std::wstring& title) {
    (void)title;
    if (g_app.tabs) InvalidateRect(g_app.tabs, nullptr, FALSE);
}

bool SamePath(const fs::path& left, const fs::path& right) {
    if (left.empty() || right.empty()) return false;
    std::error_code error;
    const fs::path a = fs::absolute(left, error).lexically_normal();
    const fs::path b = fs::absolute(right, error).lexically_normal();
    return _wcsicmp(a.c_str(), b.c_str()) == 0;
}

bool IsSnapshotInUse(const fs::path& snapshot) {
    for (const TabDocument& document : g_app.documents) {
        if (SamePath(document.snapshotPath, snapshot)) return true;
    }
    return false;
}

// Snapshot files are owned by exactly one tab for its whole lifetime. Names are
// never derived from the tab index, so closing or reordering tabs can't make two
// tabs share (and overwrite) one snapshot.
fs::path AllocateSnapshotPath() {
    for (int number = 1;; ++number) {
        fs::path candidate = g_app.recoveryDirectory /
            (L"tab-" + std::to_wstring(number) + L".snapshot");
        std::error_code error;
        if (!IsSnapshotInUse(candidate) && !fs::exists(candidate, error)) return candidate;
    }
}

// Removes snapshot files left behind by tabs that no longer exist (e.g. after a
// crash). Only call this once the session file was read successfully.
void RemoveOrphanSnapshots() {
    std::vector<fs::path> orphans;
    std::error_code error;
    for (fs::directory_iterator it(g_app.recoveryDirectory, error), end; !error && it != end; it.increment(error)) {
        std::error_code typeError;
        if (!it->is_regular_file(typeError)) continue;
        const fs::path file = it->path();
        const std::wstring name = file.filename().wstring();
        if (name.ends_with(L".snapshot.tmp") || (name.find(L".snapshot.mcn-") != std::wstring::npos && name.ends_with(L".tmp"))) {
            orphans.push_back(file);  // interrupted atomic write
        } else if (name.ends_with(L".snapshot") && !IsSnapshotInUse(file)) {
            orphans.push_back(file);
        }
    }
    for (const fs::path& file : orphans) {
        std::error_code removeError;
        fs::remove(file, removeError);
    }
}

struct DocumentFormat {
    int encoding = -1;     // -1 = application default
    int lineEnding = -1;   // -1 = application default
    int language = kLanguageAuto;
    uint64_t fileTimestamp = 0;
};

// ---- Scintilla appearance ----------------------------------------------------------------------

void ApplyScintillaStyles(HWND editor) {
    SciEditor* state = SciFind(editor);
    if (!state) return;
    const ThemePalette& palette = CurrentPalette();
    const std::string face = WideToUtf8(g_app.fontFamily);
    Sci(editor, SCI_STYLESETFONT, STYLE_DEFAULT, reinterpret_cast<sptr_t>(face.c_str()));
    Sci(editor, SCI_STYLESETSIZEFRACTIONAL, STYLE_DEFAULT, std::max(1, g_app.fontSize) * SC_FONT_SIZE_MULTIPLIER);
    Sci(editor, SCI_STYLESETFORE, STYLE_DEFAULT, palette.editorText);
    Sci(editor, SCI_STYLESETBACK, STYLE_DEFAULT, palette.editorBackground);
    Sci(editor, SCI_STYLESETBOLD, STYLE_DEFAULT, 0);
    Sci(editor, SCI_STYLECLEARALL);
    // Style number = token kind (see SciApplySyntax).
    for (int kind = 0; kind <= static_cast<int>(Tok::Column5); ++kind) {
        const SyntaxStyle style = StyleFor(static_cast<Tok>(kind));
        Sci(editor, SCI_STYLESETFORE, kind, style.color);
        Sci(editor, SCI_STYLESETBOLD, kind, style.bold ? 1 : 0);
    }
    Sci(editor, SCI_STYLESETFORE, STYLE_LINENUMBER, palette.gutterText);
    Sci(editor, SCI_STYLESETBACK, STYLE_LINENUMBER, palette.gutterBackground);
    Sci(editor, SCI_STYLESETFORE, STYLE_BRACELIGHT, palette.editorText);
    Sci(editor, SCI_STYLESETBACK, STYLE_BRACELIGHT, BracketMatchHighlightColor());
    ApplyCompletionColors(editor);
    Sci(editor, SCI_STYLESETFORE, STYLE_INDENTGUIDE, Blend(palette.editorBackground, palette.gutterText, 45));
    Sci(editor, SCI_SETCARETFORE, palette.editorText);
    Sci(editor, SCI_SETCARETLINEBACK, CurrentLineHighlightColor());
    const COLORREF selection = Blend(palette.editorBackground, palette.accent, g_app.darkTheme ? 38 : 26);
    Sci(editor, SCI_SETSELBACK, 1, selection);
    Sci(editor, SCI_SETADDITIONALSELBACK, selection);
    Sci(editor, SCI_SETSELFORE, 0, 0);
    Sci(editor, SCI_SETWHITESPACEFORE, 1, Blend(palette.editorBackground, palette.gutterText, 60));
    Sci(editor, SCI_SETVIEWWS, g_app.showWhitespace ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE);
    Sci(editor, SCI_SETINDENTATIONGUIDES, g_app.showIndentGuides ? SC_IV_LOOKBOTH : SC_IV_NONE);
    Sci(editor, SCI_SETMARGINBACKN, 1, palette.gutterBackground);
    Sci(editor, SCI_SETMARGINTYPEN, 1, SC_MARGIN_COLOUR);
    Sci(editor, SCI_SETFOLDMARGINCOLOUR, 1, palette.gutterBackground);
    Sci(editor, SCI_SETFOLDMARGINHICOLOUR, 1, palette.gutterBackground);
    Sci(editor, SCI_MARKERSETFORE, 1, palette.accent);
    Sci(editor, SCI_MARKERSETBACK, 1, palette.accent);
    for (const int marker : {SC_MARKNUM_FOLDER, SC_MARKNUM_FOLDEROPEN}) {
        Sci(editor, SCI_MARKERSETFORE, marker, palette.gutterText);
        Sci(editor, SCI_MARKERSETBACK, marker, palette.gutterText);
    }
    Sci(editor, SCI_SETMARGINLEFT, 0, Scale(kEditorTextMargin));
    state->marginKey = -1;  // the number width depends on the font
    InvalidateRect(editor, nullptr, TRUE);
}

// Line-number margin width (digits of the line count) and bookmark markers.
void SciSyncMarginsAndMarkers(TabDocument& document) {
    HWND editor = document.editor;
    SciEditor* state = SciFind(editor);
    if (!state) return;
    int digits = 3;
    for (sptr_t value = Sci(editor, SCI_GETLINECOUNT); value >= 1000; value /= 10) ++digits;
    const int key = g_app.showLineNumbers ? digits : 0;
    if (state->marginKey != key) {
        state->marginKey = key;
        const std::string sample(static_cast<size_t>(digits), '9');
        const int numbers = g_app.showLineNumbers
            ? static_cast<int>(Sci(editor, SCI_TEXTWIDTH, STYLE_LINENUMBER, reinterpret_cast<sptr_t>(sample.c_str()))) + Scale(10) : 0;
        Sci(editor, SCI_SETMARGINWIDTHN, 0, numbers);
        Sci(editor, SCI_SETMARGINWIDTHN, 1, g_app.showLineNumbers ? Scale(12) : 0);
        Sci(editor, SCI_SETMARGINWIDTHN, 2, g_app.showLineNumbers ? Scale(14) : 0);
    }
    if (state->markedBookmarks != document.bookmarks) {
        Sci(editor, SCI_MARKERDELETEALL, 1);
        for (const int line : document.bookmarks) Sci(editor, SCI_MARKERADD, line - 1, 1);
        state->markedBookmarks = document.bookmarks;
    }
}

// Fold levels from the detected {...} blocks, then each block's collapsed state.
void SciApplyFolds(TabDocument& document) {
    HWND editor = document.editor;
    if (!IsScintillaEditor(editor)) return;
    const sptr_t lines = Sci(editor, SCI_GETLINECOUNT);
    std::vector<int> delta(static_cast<size_t>(lines) + 2, 0);
    std::vector<char> header(static_cast<size_t>(lines) + 1, 0);
    std::vector<std::pair<int, bool>> heads;
    for (const FoldRegion& region : document.folds) {
        if (region.line < 0 || region.line >= lines) continue;
        const sptr_t endLine = Sci(editor, SCI_LINEFROMPOSITION, SciByteFromU16(editor, std::max(region.start, region.end - 1)));
        if (endLine <= region.line) continue;
        ++delta[static_cast<size_t>(region.line) + 1];
        --delta[static_cast<size_t>(endLine) + 1];
        header[static_cast<size_t>(region.line)] = 1;
        heads.emplace_back(region.line, region.collapsed);
    }
    int depth = 0;
    for (sptr_t line = 0; line < lines; ++line) {
        depth += delta[static_cast<size_t>(line)];
        const int level = (SC_FOLDLEVELBASE + depth) | (header[static_cast<size_t>(line)] ? SC_FOLDLEVELHEADERFLAG : 0);
        if (Sci(editor, SCI_GETFOLDLEVEL, line) != level) Sci(editor, SCI_SETFOLDLEVEL, line, level);
    }
    for (const auto& [line, collapsed] : heads) {
        const bool expanded = Sci(editor, SCI_GETFOLDEXPANDED, line) != 0;
        if (expanded == collapsed) Sci(editor, SCI_FOLDLINE, line, collapsed ? SC_FOLDACTION_CONTRACT : SC_FOLDACTION_EXPAND);
    }
}

// A click in the margins: a fold marker toggles its block, anywhere else a bookmark.
void SciMarginClick(HWND editor, Sci_Position position, int margin) {
    for (size_t index = 0; index < g_app.documents.size(); ++index) {
        TabDocument& document = g_app.documents[index];
        if (document.editor != editor) continue;
        const int line = static_cast<int>(Sci(editor, SCI_LINEFROMPOSITION, position));
        if (margin == 2 && (Sci(editor, SCI_GETFOLDLEVEL, line) & SC_FOLDLEVELHEADERFLAG) != 0) {
            DetectFoldRegions(document);
            for (FoldRegion& region : document.folds) {
                if (region.line != line) continue;
                region.collapsed = !region.collapsed;
                SciApplyFolds(document);
                g_app.stateDirty = true;
                return;
            }
        }
        ToggleBookmarkAtLine(static_cast<int>(index), line + 1);
        return;
    }
}

// RichEdit wraps against the window when the target line width is 0 and never
// wraps when it is 1; the WS_HSCROLL style alone does not change wrapping.
void ApplyWordWrap(HWND editor) {
    if (!editor) return;
    if (IsScintillaEditor(editor)) {
        Sci(editor, SCI_SETWRAPMODE, g_app.wordWrap ? SC_WRAP_WORD : SC_WRAP_NONE);
        Sci(editor, SCI_SETHSCROLLBAR, g_app.wordWrap ? 0 : 1);
        return;
    }
    SendMessageW(editor, EM_SETTARGETDEVICE, 0, g_app.wordWrap ? 0 : 1);
    const LONG style = GetWindowLongW(editor, GWL_STYLE);
    const LONG wanted = g_app.wordWrap ? (style & ~WS_HSCROLL) : (style | WS_HSCROLL);
    if (wanted == style) return;
    SetWindowLongW(editor, GWL_STYLE, wanted);
    SetWindowPos(editor, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

// RichEdit's no-wrap mode keeps a placeholder horizontal scrollbar (range
// 0-100, page 0) even when every line fits. Show it only when there is
// something to scroll.
void UpdateHorizontalScrollbar(HWND editor) {
    static bool updating = false;
    if (!editor || updating || IsScintillaEditor(editor)) return;
    updating = true;
    bool needed = false;
    if (!g_app.wordWrap) {
        SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_PAGE};
        if (GetScrollInfo(editor, SB_HORZ, &info)) {
            needed = info.nPage > 0 && info.nMax - info.nMin + 1 > static_cast<int>(info.nPage);
        }
    }
    ShowScrollBar(editor, SB_HORZ, needed ? TRUE : FALSE);
    updating = false;
}

void ApplyWordWrapAll() {
    for (const TabDocument& document : g_app.documents) {
        ApplyWordWrap(document.editor);
        UpdateHorizontalScrollbar(document.editor);
    }
    RefreshGutter();
}

// RichEdit stores multiple line spacing in twentieths of a line.  Formatting
// the complete document keeps the setting consistent across every paragraph,
// while the event guard and modify flag preservation ensure this view option
// never turns a clean document into an unsaved one.
// "Top spacing" is the gap between the top of the editor and the first line
// of text, nothing else. RichEdit keeps a custom top inset of its text area
// through resizes and margin changes, so setting it once is enough.
void ApplyEditorTopInset(HWND editor) {
    if (!editor || IsScintillaEditor(editor)) return;  // Scintilla: LayoutChildren leaves the gap
    // A rectangle set while the editor has no size yet is turned into
    // left 0 / top 0 and stays so; it is applied on the first WM_SIZE instead.
    RECT client{};
    GetClientRect(editor, &client);
    if (client.right <= Scale(kEditorTextMargin) || client.bottom <= Scale(g_app.topSpacingPixels)) return;
    RECT format{};
    SendMessageW(editor, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&format));
    // The left edge is set here too: once a custom text rectangle exists,
    // RichEdit no longer applies EM_SETMARGINS to it.
    const LONG top = Scale(g_app.topSpacingPixels);
    const LONG left = Scale(kEditorTextMargin);
    if (format.top == top && format.left == left) return;
    format.top = top;
    format.left = left;
    SendMessageW(editor, EM_SETRECT, 0, reinterpret_cast<LPARAM>(&format));
}

void ApplyEditorLineSpacing(HWND editor) {
    if (!editor) return;
    if (IsScintillaEditor(editor)) {
        // Same line box as for RichEdit: font height + 2 px, times the spacing,
        // as extra space split above and below the text.
        HDC dc = GetDC(editor);
        TEXTMETRICW metrics{};
        HGDIOBJ previous = SelectObject(dc, g_app.editorFont ? g_app.editorFont : GetStockObject(DEFAULT_GUI_FONT));
        GetTextMetricsW(dc, &metrics);
        SelectObject(dc, previous);
        ReleaseDC(editor, dc);
        const int basePixels = std::max(1, static_cast<int>(metrics.tmHeight) + Scale(2));
        const int linePixels = std::max(basePixels, MulDiv(basePixels, g_app.lineSpacingPercent, 100));
        const int extra = linePixels - static_cast<int>(metrics.tmHeight);
        Sci(editor, SCI_SETEXTRAASCENT, extra / 2);
        Sci(editor, SCI_SETEXTRADESCENT, extra - extra / 2);
        return;
    }
    EditorEventMute mute(editor);
    const SelectionState savedSelection = CaptureSelection(editor);
    const LONG firstVisibleLine = static_cast<LONG>(SendMessageW(editor, EM_GETFIRSTVISIBLELINE, 0, 0));
    const LRESULT wasModified = SendMessageW(editor, EM_GETMODIFY, 0, 0);

    PARAFORMAT2 format{};
    format.cbSize = sizeof(format);
    // PFM_SPACEBEFORE with 0 clears the per-paragraph gap older builds used
    // for "top spacing"; that is now an inset above the text area instead.
    format.dwMask = PFM_LINESPACING | PFM_SPACEBEFORE;
    // Use one fixed paragraph line box for the whole document.  RichEdit's
    // multiple-line mode derives the box from the selected glyph run, so a
    // CJK fallback font can make Chinese lines visibly taller than Latin
    // lines.  Exact spacing keeps both scripts on the same baseline grid.
    HDC dc = GetDC(editor);
    TEXTMETRICW metrics{};
    if (dc) {
        HFONT font = g_app.editorFont != nullptr
            ? g_app.editorFont : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        HGDIOBJ previous = SelectObject(dc, font);
        GetTextMetricsW(dc, &metrics);
        SelectObject(dc, previous);
        ReleaseDC(editor, dc);
    }
    const int basePixels = std::max(1, static_cast<int>(metrics.tmHeight) + Scale(2));
    const int requestedPixels = MulDiv(basePixels, g_app.lineSpacingPercent, 100);
    const int linePixels = std::max(basePixels, requestedPixels);
    const int lineTwips = std::clamp(MulDiv(linePixels, 1440, static_cast<int>(g_app.dpi)), 120, 720);
    format.bLineSpacingRule = tomLineSpaceExactly;
    format.dyLineSpacing = lineTwips;
    format.dySpaceBefore = 0;

    SendMessageW(editor, EM_SETSEL, 0, -1);
    SendMessageW(editor, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&format));
    RestoreSelection(editor, savedSelection);
    ApplyEditorTopInset(editor);
    SendMessageW(editor, EM_SETMODIFY, wasModified ? TRUE : FALSE, 0);

    const LONG nowVisibleLine = static_cast<LONG>(SendMessageW(editor, EM_GETFIRSTVISIBLELINE, 0, 0));
    if (firstVisibleLine != nowVisibleLine) {
        SendMessageW(editor, EM_LINESCROLL, 0, firstVisibleLine - nowVisibleLine);
    }
}

void ApplyEditorLineSpacingAll() {
    if (g_app.window) LayoutChildren(g_app.window);
    for (const TabDocument& document : g_app.documents) {
        ApplyEditorLineSpacing(document.editor);
    }
    RefreshGutter();
    g_app.stateDirty = true;
}

void SetLineSpacingPercent(int percent) {
    g_app.lineSpacingPercent = std::clamp(percent, 50, 300);
    ApplyEditorLineSpacingAll();
    SetMenuState();
}

void OpenCustomLineSpacingDialog() {
    std::wostringstream initial;
    initial << std::fixed << std::setprecision(2)
            << (static_cast<double>(g_app.lineSpacingPercent) / 100.0);
    std::wstring value = initial.str();
    std::vector<std::wstring> values{value};
    if (!PromptForText(L"自定义行距", {L"行距倍数（0.50 - 3.00，例如 1.25）："}, values, nullptr, nullptr)) {
        return;
    }
    value = values.front();

    size_t consumed = 0;
    double multiplier = 0.0;
    try {
        multiplier = std::stod(value, &consumed);
    } catch (...) {
        multiplier = 0.0;
    }
    while (consumed < value.size() && iswspace(value[consumed])) ++consumed;
    if (consumed != value.size() || !std::isfinite(multiplier) || multiplier < 0.5 || multiplier > 3.0) {
        MessageBoxW(g_app.window, L"请输入 0.50 到 3.00 之间的行距倍数。", kWindowTitle, MB_ICONWARNING);
        return;
    }
    SetLineSpacingPercent(static_cast<int>(std::lround(multiplier * 100.0)));
}

void OpenCustomTopSpacingDialog() {
    std::wstring value = std::to_wstring(g_app.topSpacingPixels);
    std::vector<std::wstring> values{value};
    if (!PromptForText(L"自定义顶部间距", {L"编辑区顶部与第一行文字之间的距离（像素，0 - 40）："}, values, nullptr, nullptr)) {
        return;
    }
    int pixels = -1;
    size_t consumed = 0;
    try {
        pixels = std::stoi(values.front(), &consumed);
    } catch (...) {
        pixels = -1;
    }
    while (consumed < values.front().size() && iswspace(values.front()[consumed])) ++consumed;
    if (consumed != values.front().size() || pixels < 0 || pixels > 40) {
        MessageBoxW(g_app.window, L"请输入 0 到 40 之间的像素值。", kWindowTitle, MB_ICONWARNING);
        return;
    }
    g_app.topSpacingPixels = pixels;
    ApplyEditorLineSpacingAll();
    SetMenuState();
}

// Puts text into a document's (empty) editor and sets up everything derived
// from it. Used for new tabs and for deferred tabs restored from the session.
void LoadDocumentText(TabDocument& document, const std::wstring& text, bool modified) {
    const bool largeFileMode = text.size() >= (8ull << 20);
    document.largeFileMode = largeFileMode;
    if (IsScintillaEditor(document.editor)) {
        HWND editor = document.editor;
        {
        EditorEventMute mute(editor);
        ApplyEditorTheme(editor);
        ApplyEditorLineSpacing(editor);
        ApplyWordWrap(editor);
        SciSetAllText(editor, text);
        if (!largeFileMode) {
            DetectFoldRegions(document);
            if (LanguageFromPath(document.path) == kLanguagePlain) document.sniffedLanguage = SniffLanguage(text);
        }
        if (modified) SendMessageW(editor, EM_SETMODIFY, TRUE, 0);
        document.textHash = HashText(text);
        document.logicalLineCount = CountRealLines(text);
        document.textLength = EditorTextLength(editor);
        document.syntaxColored.clear();
        document.syntaxStale = true;
        }
        SendMessageW(editor, EM_SETEVENTMASK, 0, kEditorEventMask);
        SciSyncMarginsAndMarkers(document);
        return;
    }

    // Loading a large buffer must not cause RichEdit to repaint or notify the
    // parent for every internal insertion. Stream UTF-16 into the control so
    // RichEdit can grow its document in bounded chunks instead of receiving a
    // single multi-megabyte WM_SETTEXT payload. A control that already has a
    // size (a deferred tab) is shrunk meanwhile: RichEdit lays text out as it
    // arrives, which at full size more than doubles the time.
    RECT placed{};
    GetWindowRect(document.editor, &placed);
    MapWindowPoints(nullptr, GetParent(document.editor), reinterpret_cast<POINT*>(&placed), 2);
    const bool resized = placed.right - placed.left > 1 || placed.bottom - placed.top > 1;
    StreamFocusGuard focus(document.editor);
    if (resized) SetWindowPos(document.editor, nullptr, 0, 0, 1, 1, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(document.editor, WM_SETREDRAW, FALSE, 0);
    SendMessageW(document.editor, EM_SETEVENTMASK, 0, 0);
    SendMessageW(document.editor, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
    SendMessageW(document.editor, WM_SETFONT,
        reinterpret_cast<WPARAM>(g_app.editorFont != nullptr
            ? g_app.editorFont : GetStockObject(DEFAULT_GUI_FONT)), FALSE);
    SendMessageW(document.editor, EM_SETMARGINS, EC_LEFTMARGIN, MAKELPARAM(Scale(kEditorTextMargin), 0));
    // Format the empty document first and stream the text into it as a
    // replacement of the (empty) selection, so the text takes that format as
    // it arrives. Formatting afterwards walked every run and paragraph again:
    // about 2 s at 20 MB, mostly the line spacing.
    // Keep the selected Latin font, but allow RichEdit to choose a proper
    // fallback face for CJK text instead of drawing replacement boxes.
    ApplyEditorTheme(document.editor);
    ApplyEditorTypography(document.editor);
    ApplyEditorLineSpacing(document.editor);
    ApplyWordWrap(document.editor);
    SendMessageW(document.editor, EM_SETSEL, 0, -1);
    {
        // The streamed text takes the insertion point's format, and RichEdit
        // moves that to a CJK font when a Chinese keyboard layout is active
        // while the (empty) editor has focus, as a restored tab's has. Set it
        // explicitly to the editor font.
        LOGFONTW font{};
        GetObjectW(g_app.editorFont != nullptr ? g_app.editorFont : GetStockObject(DEFAULT_GUI_FONT), sizeof(font), &font);
        CHARFORMAT2W format{};
        format.cbSize = sizeof(format);
        format.dwMask = CFM_FACE | CFM_CHARSET | CFM_SIZE | CFM_COLOR | CFM_BACKCOLOR | CFM_BOLD | CFM_ITALIC;
        wcsncpy_s(format.szFaceName, font.lfFaceName, _TRUNCATE);
        format.bCharSet = font.lfCharSet;
        format.yHeight = static_cast<LONG>(std::max(1, g_app.fontSize) * 20);
        format.crTextColor = EditorForeground();
        format.crBackColor = EditorBackground();
        format.dwEffects = 0;
        SendMessageW(document.editor, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&format));
    }
    // Never WM_SETTEXT here: for large text it runs for minutes (see
    // StreamIntoEditor). The fallback is only for a stream that took nothing.
    if (StreamIntoEditor(document.editor, text, true) == 0 && !text.empty()) {
        SetWindowTextW(document.editor, text.c_str());
        ApplyEditorTheme(document.editor);
        ApplyEditorTypography(document.editor);
        ApplyEditorLineSpacing(document.editor);
    }
    SendMessageW(document.editor, EM_SETSEL, 0, 0);
    // RichEdit's undo journal can otherwise duplicate a large buffer for
    // every edit. The document remains fully editable and is saved by the
    // normal path; only the memory-heavy journal is disabled. (100 is
    // RichEdit's default, for a reload that is no longer large.)
    SendMessageW(document.editor, EM_SETUNDOLIMIT, largeFileMode ? 0 : 100, 0);
    // Fold detection and content sniffing both scan the whole buffer. Large
    // files intentionally stay in the lightweight plain-text path.
    if (!largeFileMode) {
        DetectFoldRegions(document);
        if (LanguageFromPath(document.path) == kLanguagePlain) document.sniffedLanguage = SniffLanguage(text);
    }
    SendMessageW(document.editor, EM_EMPTYUNDOBUFFER, 0, 0);  // loading is not an undoable edit
    SendMessageW(document.editor, EM_SETMODIFY, modified ? TRUE : FALSE, 0);
    // The source text is already available here. Hashing and counting it avoids
    // another full-sized copy from RichEdit during the load path.
    document.textHash = HashText(text);
    document.logicalLineCount = CountRealLines(text);
    document.textLength = EditorTextLength(document.editor);
    SendMessageW(document.editor, EM_SETEVENTMASK, 0, kEditorEventMask);
    SendMessageW(document.editor, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(document.editor, nullptr, TRUE);
    if (resized) SetWindowPos(document.editor, nullptr, 0, 0, placed.right - placed.left, placed.bottom - placed.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// Large UTF-8 files into a Scintilla tab as bytes (SciReadUtf8File). False:
// not applicable, use ReadTextFile + LoadDocumentText.
bool LoadDocumentBytes(TabDocument& document, const fs::path& path, bool modified, int* encoding, int* lineEnding) {
    if (!IsScintillaEditor(document.editor)) return false;
    std::error_code error;
    if (fs::file_size(path, error) < kSciByteLoadBytes || error) return false;
    std::vector<char> bytes;
    int detectedEncoding = 0, detectedLineEnding = -1;
    if (!SciReadUtf8File(path, bytes, detectedEncoding, detectedLineEnding)) return false;
    HWND editor = document.editor;
    {
        EditorEventMute mute(editor);
        ApplyEditorTheme(editor);
        ApplyEditorLineSpacing(editor);
        ApplyWordWrap(editor);
        const uint64_t sizeHash = bytes.size() * 0x9E3779B97F4A7C15ull;
        SciLoadUtf8(editor, std::move(bytes));
        if (modified) SendMessageW(editor, EM_SETMODIFY, TRUE, 0);
        document.largeFileMode = true;
        document.textHash = sizeHash | 1;
        document.logicalLineCount = static_cast<int>(Sci(editor, SCI_GETLINECOUNT));
        document.textLength = EditorTextLength(editor);
        document.syntaxColored.clear();
        document.folds.clear();
    }
    SendMessageW(editor, EM_SETEVENTMASK, 0, kEditorEventMask);
    SciSyncMarginsAndMarkers(document);
    if (encoding) *encoding = detectedEncoding;
    if (lineEnding) *lineEnding = detectedLineEnding >= 0 ? detectedLineEnding : g_app.lineEndingIndex;
    return true;
}

// Reads a deferred tab's text now (see TabDocument::deferredLoad).
void LoadDeferredDocument(TabDocument& document) {
    if (!document.deferredLoad) return;
    document.deferredLoad = false;  // first: the reads below must not come back here
    HCURSOR previous = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    std::wstring text;
    bool loaded = false;
    if (document.deferredFromFile) {
        int encoding = 0;
        int lineEnding = 0;
        if (LoadDocumentBytes(document, document.deferredSource, document.modified, &encoding, &lineEnding)) {
            document.encoding = encoding;
            document.lineEnding = lineEnding;
            document.fileTimestamp = FileTimestamp(document.deferredSource);
            SetCursor(previous);
            return;
        }
        loaded = ReadTextFile(document.deferredSource, text, &encoding, &lineEnding);
        if (loaded) {
            document.encoding = encoding;
            document.lineEnding = lineEnding;
            document.fileTimestamp = FileTimestamp(document.deferredSource);
        }
    } else {
        if (LoadDocumentBytes(document, document.deferredSource, document.modified, nullptr, nullptr)) {
            SetCursor(previous);
            return;
        }
        loaded = ReadTextFile(document.deferredSource, text);
    }
    if (!loaded) {
        MessageBoxW(g_app.window, (L"无法读取“" + document.title + L"”：\n" + document.deferredSource.wstring()).c_str(), kWindowTitle, MB_ICONWARNING);
    }
    LoadDocumentText(document, text, document.modified);
    SetCursor(previous);
}

void EnsureEditorLoaded(HWND editor) {
    if (!editor) return;
    for (TabDocument& document : g_app.documents) {
        if (document.editor == editor) {
            if (document.deferredLoad) LoadDeferredDocument(document);
            return;
        }
    }
}

int CreateDocument(std::wstring path, std::wstring title, std::wstring text,
    bool untitled, bool modified, int64_t caret, int64_t anchor, int firstVisibleLine,
    const fs::path* explicitSnapshot = nullptr, const DocumentFormat& format = {}) {
    TabDocument document;
    document.path = std::move(path);
    document.untitled = untitled;
    document.modified = modified;
    document.caret = caret;
    document.anchor = anchor;
    document.firstVisibleLine = firstVisibleLine;
    document.encoding = format.encoding >= 0 && format.encoding < kEncodingCount
        ? format.encoding : std::clamp(g_app.encodingIndex, 0, kEncodingCount - 1);
    document.lineEnding = format.lineEnding >= 0 && format.lineEnding < kLineEndingCount
        ? format.lineEnding : std::clamp(g_app.lineEndingIndex, 0, kLineEndingCount - 1);
    document.language = std::clamp(format.language, 0, kLanguageCount - 1);
    document.fileTimestamp = format.fileTimestamp;
    document.title = title.empty()
        ? (document.untitled ? std::wstring(L"Untitled-") + std::to_wstring(g_app.nextUntitledNumber++) : FileTitle(document.path))
        : std::move(title);
    if (document.untitled && document.title.rfind(L"Untitled-", 0) == 0) {
        try {
            const int number = std::stoi(document.title.substr(9));
            g_app.nextUntitledNumber = std::max(g_app.nextUntitledNumber, number + 1);
        } catch (...) {
        }
    }

    document.snapshotPath = (explicitSnapshot != nullptr && !explicitSnapshot->empty() &&
                             !IsSnapshotInUse(*explicitSnapshot))
        ? *explicitSnapshot
        : AllocateSnapshotPath();

    document.editor = CreateScintillaEditor(g_app.window, g_app.instance);

    if (!document.editor) {
        return -1;
    }

    const WNDPROC oldEditorProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
        document.editor, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(Guarded<EditorProc>)));
    if (oldEditorProc != nullptr) {
        g_editorProcs[document.editor] = oldEditorProc;
    }

    LoadDocumentText(document, text, modified);
    ShowWindow(document.editor, SW_HIDE);

    g_app.documents.push_back(std::move(document));
    AddTabToControl(g_app.documents.back().title);
    UpdateTabTitle(static_cast<int>(g_app.documents.size() - 1));
    if (!g_app.loading) LayoutChildren(g_app.window);  // session restore lays out once at the end
    return static_cast<int>(g_app.documents.size() - 1);
}

bool SaveDocument(int index, bool saveAs) {
    if (index < 0 || index >= static_cast<int>(g_app.documents.size())) {
        return false;
    }

    TabDocument& document = g_app.documents[static_cast<size_t>(index)];
    fs::path target = document.path;

    if (saveAs || document.untitled || target.empty()) {
        std::vector<wchar_t> fileName(32768, L'\0');  // long paths
        if (!document.path.empty()) {
            wcsncpy_s(fileName.data(), fileName.size(), document.path.c_str(), _TRUNCATE);
        } else if (document.title.rfind(L"Untitled-", 0) != 0) {
            wcsncpy_s(fileName.data(), fileName.size(), document.title.c_str(), _TRUNCATE);
        }

        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = g_app.window;
        dialog.lpstrFilter = L"All files\0*.*\0Text files\0*.txt;*.md;*.log;*.json;*.cpp;*.h\0";
        dialog.lpstrFile = fileName.data();
        dialog.nMaxFile = static_cast<DWORD>(fileName.size());
        dialog.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT;
        dialog.lpstrDefExt = L"txt";
        if (!GetSaveFileNameW(&dialog)) {
            return false;
        }
        target = fileName.data();
    }

    // Another program changed the file since we loaded or saved it.
    if (!document.untitled && document.fileTimestamp != 0 && SamePath(document.path, target)) {
        const uint64_t onDisk = FileTimestamp(target);
        if (onDisk != 0 && onDisk != document.fileTimestamp) {
            const std::wstring question = L"“" + document.title + L"”在打开后已被其他程序修改。\n\n"
                L"是：用当前内容覆盖磁盘上的文件\n否：不保存（可先用“重新加载”或比较功能查看差异）";
            if (MessageBoxW(g_app.window, question.c_str(), kWindowTitle, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return false;
        }
    }

    if (IsScintillaEditor(document.editor) && (document.encoding == 0 || document.encoding == 1) &&
        Sci(document.editor, SCI_GETLENGTH) >= static_cast<sptr_t>(1 << 20)) {
        if (!WriteAtomicFile(target, SciEncodeUtf8(document.editor, document.lineEnding, document.encoding == 1))) {
            MessageBoxW(g_app.window, L"文件保存失败，请检查路径和权限。", kWindowTitle, MB_ICONERROR);
            return false;
        }
        return FinishDocumentSave(index, target);
    }
    const std::wstring text = GetWindowTextValue(document.editor);
    if (document.encoding == kEncodingAnsi && !IsAnsiRepresentable(text)) {
        const int choice = MessageBoxW(g_app.window,
            L"当前内容包含 ANSI 编码无法表示的字符，按 ANSI 保存会变成“?”。\n"
            L"选择“是”改用 UTF-8 保存，“否”仍按 ANSI 保存。",
            kWindowTitle, MB_YESNOCANCEL | MB_ICONWARNING);
        if (choice == IDCANCEL) return false;
        if (choice == IDYES) document.encoding = 0;
    }
    if (!WriteTextFile(target, text, document.encoding, document.lineEnding)) {
        MessageBoxW(g_app.window, L"文件保存失败，请检查路径和权限。", kWindowTitle, MB_ICONERROR);
        return false;
    }
    return FinishDocumentSave(index, target);
}

// The file was written: the tab now shows it, unmodified.
bool FinishDocumentSave(int index, const fs::path& target) {
    TabDocument& document = g_app.documents[static_cast<size_t>(index)];
    const bool pathChanged = !SamePath(document.path, target);
    document.path = target.wstring();
    document.title = FileTitle(target);
    document.untitled = false;
    document.modified = false;
    document.recoveryDirty = true;
    document.fileTimestamp = FileTimestamp(target);
    SendMessageW(document.editor, EM_SETMODIFY, FALSE, 0);
    if (pathChanged && document.language == kLanguageAuto) HighlightDocument(document);
    UpdateTabTitle(index);
    UpdateStatusBar();
    g_app.stateDirty = true;
    // The file itself is saved; a failing session/recovery write must not
    // make closing the tab or the app think the save failed.
    if (!PersistAll(false)) ShowNotice(L"文件已保存，但会话数据写入失败（检查磁盘空间或数据目录权限）");
    return true;
}

bool SaveAllDocuments() {
    bool saved = true;
    for (int index = 0; index < static_cast<int>(g_app.documents.size()); ++index) {
        if (g_app.documents[static_cast<size_t>(index)].modified && !SaveDocument(index, false)) {
            saved = false;
            break;
        }
    }
    if (saved) ShowNotice(L"已保存全部标签");
    return saved;
}

bool OpenLogViewer(const std::wstring& path);

bool OpenFileInNewTab(const fs::path& path) {
    for (size_t index = 0; index < g_app.documents.size(); ++index) {
        const TabDocument& existing = g_app.documents[index];
        if (!existing.untitled && SamePath(existing.path, path)) {
            SelectTab(static_cast<int>(index));
            return true;
        }
    }

    std::error_code sizeError;
    const uintmax_t bytes = fs::file_size(path, sizeError);
    // Scintilla edits files up to 1 GB (UTF-16 positions must fit in 31 bits,
    // and memory is about the file size); larger ones open in the viewer.
    constexpr uintmax_t kLargeFilePromptLimit = 1ull << 30;
    constexpr uintmax_t kLargeFileHardLimit = 1ull << 30;
    wchar_t sizeBuffer[64]{};
    if (bytes >= (1ull << 30)) swprintf_s(sizeBuffer, L"%.1f GB", bytes / static_cast<double>(1ull << 30));
    else swprintf_s(sizeBuffer, L"%.1f MB", bytes / static_cast<double>(1ull << 20));
    const std::wstring sizeText = sizeBuffer;
    if (!sizeError && bytes >= kLargeFileHardLimit) {
        const std::wstring message = L"“" + path.filename().wstring() + L"”有 " + sizeText +
            L"。\n\n该文件将使用大文件查看器打开。查看器采用文件映射和后台索引，不会把整个文件载入编辑器内存。\n\n大文件查看器为只读模式，支持筛选、关键字匹配、复制和实时跟踪。";
        MessageBoxW(g_app.window, message.c_str(), kWindowTitle, MB_OK | MB_ICONINFORMATION);
        return OpenLogViewer(path.wstring());
    }
    if (!sizeError && bytes > kLargeFilePromptLimit) {
        const std::wstring question = L"“" + path.filename().wstring() + L"”有 " + sizeText +
            L"。\n\n是：用大文件查看器打开（只读，不整体载入内存，支持筛选和实时跟踪）\n否：进入大文件编辑模式（适合几百 MB 以内的文件）";
        const int choice = MessageBoxW(g_app.window, question.c_str(), kWindowTitle, MB_YESNOCANCEL | MB_ICONQUESTION);
        if (choice == IDCANCEL) return false;
        if (choice == IDYES) return OpenLogViewer(path.wstring());
    }

    std::wstring text;
    DocumentFormat format;
    if (!sizeError && bytes >= kSciByteLoadBytes) {
        // Large: an empty tab first, then the file's bytes into it.
        HCURSOR previousCursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
        const int index = CreateDocument(path.wstring(), FileTitle(path), {}, false, false, 0, 0, 0, nullptr, format);
        if (index >= 0) {
            TabDocument& created = g_app.documents[static_cast<size_t>(index)];
            int encoding = 0, lineEnding = 0;
            if (LoadDocumentBytes(created, path, false, &encoding, &lineEnding)) {
                created.encoding = encoding;
                created.lineEnding = lineEnding;
                created.fileTimestamp = FileTimestamp(path);
                SetCursor(previousCursor);
                SelectTab(index);
                g_app.stateDirty = true;
                return true;
            }
            // Not UTF-8: drop the tab and use the normal path.
            DestroyWindow(created.editor);
            g_app.documents.erase(g_app.documents.begin() + index);
        }
        SetCursor(previousCursor);
    }
    if (!ReadTextFile(path, text, &format.encoding, &format.lineEnding)) {
        MessageBoxW(g_app.window, L"文件打开失败，请检查路径和权限。", kWindowTitle, MB_ICONERROR);
        return false;
    }
    if (HasNulCharacter(text)) {
        MessageBoxW(g_app.window, (path.filename().wstring() + L"\n\n" + kNulFileMessage).c_str(), kWindowTitle, MB_ICONWARNING);
        return false;
    }
    format.fileTimestamp = FileTimestamp(path);

    const int index = CreateDocument(path.wstring(), FileTitle(path), std::move(text),
        false, false, 0, 0, 0, nullptr, format);
    if (index < 0) {
        return false;
    }
    if (g_app.previewAutoOpen && !g_app.documents[static_cast<size_t>(index)].largeFileMode &&
        IsPreviewable(g_app.documents[static_cast<size_t>(index)])) {
        g_app.documents[static_cast<size_t>(index)].previewOpen = true;
    }
    SelectTab(index);
    g_app.stateDirty = true;  // the autosave timer writes the session within two seconds
    return true;
}

void NewDocument() {
    const int index = CreateDocument({}, {}, {}, true, false, 0, 0, 0);
    if (index >= 0) {
        SelectTab(index);
        g_app.stateDirty = true;  // nothing to lose yet; the autosave timer writes it
    }
}

bool PrepareDocumentClose(TabDocument& document) {
    if (!document.modified) return true;
    if (g_app.closeBehavior == CloseBehavior::Direct) return true;
    if (g_app.closeBehavior == CloseBehavior::Save) {
        const int index = static_cast<int>(&document - g_app.documents.data());
        return SaveDocument(index, false);
    }

    const int choice = MessageBoxW(g_app.window,
        L"当前标签还有未保存修改，是否保存？\n选择“否”会直接关闭并丢弃修改。",
        kWindowTitle, MB_YESNOCANCEL | MB_ICONQUESTION);
    if (choice == IDCANCEL) return false;
    if (choice == IDYES) {
        const int index = static_cast<int>(&document - g_app.documents.data());
        return SaveDocument(index, false);
    }
    return true;
}

void RememberClosedTab(TabDocument& document) {
    CaptureEditorState(document);
    ClosedTab closed;
    closed.path = document.path;
    closed.title = document.title;
    if (document.deferredLoad) {
        // Never shown: read its text from where it would have been loaded,
        // rather than loading it into the editor that is about to close.
        if (!ReadTextFile(document.deferredSource, closed.text)) closed.text.clear();
    } else {
        closed.text = GetWindowTextValue(document.editor);
    }
    closed.untitled = document.untitled;
    closed.modified = document.modified;
    closed.pinned = document.pinned;
    closed.caret = document.caret;
    closed.anchor = document.anchor;
    closed.firstVisibleLine = document.firstVisibleLine;
    closed.encoding = document.encoding;
    closed.lineEnding = document.lineEnding;
    closed.language = document.language;
    closed.fileTimestamp = document.fileTimestamp;
    closed.bookmarks = document.bookmarks;
    g_app.closedTabs.insert(g_app.closedTabs.begin(), std::move(closed));
    constexpr size_t kClosedTabHistoryLimit = 30;
    if (g_app.closedTabs.size() > kClosedTabHistoryLimit) {
        g_app.closedTabs.resize(kClosedTabHistoryLimit);
    }
}

void ReopenClosedDocument() {
    if (g_app.closedTabs.empty()) return;
    ClosedTab closed = std::move(g_app.closedTabs.front());
    g_app.closedTabs.erase(g_app.closedTabs.begin());
    DocumentFormat format;
    format.encoding = closed.encoding;
    format.lineEnding = closed.lineEnding;
    format.language = closed.language;
    format.fileTimestamp = closed.fileTimestamp;
    if (!closed.modified && !closed.untitled && !closed.path.empty()) {
        std::wstring currentText;
        int encoding = format.encoding;
        int lineEnding = format.lineEnding;
        if (ReadTextFile(closed.path, currentText, &encoding, &lineEnding)) {
            closed.text = std::move(currentText);
            format.encoding = encoding;
            format.lineEnding = lineEnding;
            format.fileTimestamp = FileTimestamp(closed.path);
        }
    }
    const int index = CreateDocument(closed.path, closed.title, std::move(closed.text), closed.untitled,
        closed.modified, closed.caret, closed.anchor, closed.firstVisibleLine, nullptr, format);
    if (index < 0) return;
    g_app.documents[static_cast<size_t>(index)].bookmarks = std::move(closed.bookmarks);
    g_app.documents[static_cast<size_t>(index)].pinned = closed.pinned;
    NormalizeBookmarks(g_app.documents[static_cast<size_t>(index)]);
    SelectTab(index);
    PersistAll(false);
}

bool CloseDocument(int index) {
    if (index < 0 || index >= static_cast<int>(g_app.documents.size())) {
        return false;
    }

    TabDocument& document = g_app.documents[static_cast<size_t>(index)];
    if (!PrepareDocumentClose(document)) return false;

    RememberClosedTab(document);

    const fs::path snapshot = document.snapshotPath;
    CancelRecoveryWrite(snapshot);  // or a queued write would bring the file back
    CompletionEditorClosed(document.editor);
    SplitDocumentClosing(document.editor);
    DestroyWindow(document.editor);
    g_app.documents.erase(g_app.documents.begin() + index);
    if (g_app.tabs) InvalidateRect(g_app.tabs, nullptr, FALSE);

    std::error_code error;
    fs::remove(snapshot, error);

    if (g_app.documents.empty()) {
        g_app.activeIndex = -1;
        NewDocument();
        return true;
    }

    const int nextIndex = std::min(index, static_cast<int>(g_app.documents.size()) - 1);
    g_app.activeIndex = -1;
    SelectTab(nextIndex);
    g_app.stateDirty = true;
    PersistAll(false);
    return true;
}

bool CloseAllDocuments() {
    while (g_app.documents.size() > 1) {
        if (!CloseDocument(static_cast<int>(g_app.documents.size()) - 1)) return false;
    }
    if (!g_app.documents.empty() && !CloseDocument(0)) return false;
    return true;
}

bool ConfirmCloseCompareWindows();

bool PrepareApplicationClose() {
    if (!ConfirmCloseCompareWindows()) return false;
    std::vector<int> modified;
    for (size_t index = 0; index < g_app.documents.size(); ++index) {
        if (g_app.documents[index].modified) modified.push_back(static_cast<int>(index));
    }
    if (modified.empty() || g_app.closeBehavior == CloseBehavior::Direct) return true;

    if (g_app.closeBehavior == CloseBehavior::Save) {
        for (const int index : modified) {
            if (!SaveDocument(index, false)) return false;
        }
        return true;
    }

    const int choice = MessageBoxW(g_app.window,
        L"有未保存的标签。是否保存全部修改后退出？\n选择“否”会退出，但仍保留会话恢复内容。",
        kWindowTitle, MB_YESNOCANCEL | MB_ICONQUESTION);
    if (choice == IDCANCEL) return false;
    if (choice == IDYES) {
        for (const int index : modified) {
            if (!SaveDocument(index, false)) return false;
        }
    }
    return true;
}

void OpenFileDialog() {
    // Room for many selected files (the names come back as one list).
    std::vector<wchar_t> buffer(1 << 16, L'\0');
    wchar_t* fileName = buffer.data();
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = g_app.window;
    dialog.lpstrFilter = L"All files\0*.*\0Text files\0*.txt;*.md;*.log;*.json;*.cpp;*.h\0";
    dialog.lpstrFile = fileName;
    dialog.nMaxFile = static_cast<DWORD>(buffer.size());
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT;

    if (!GetOpenFileNameW(&dialog)) {
        return;
    }

    if (dialog.Flags & OFN_ALLOWMULTISELECT) {
        const wchar_t* cursor = fileName;
        const std::wstring directory = cursor;
        cursor += directory.size() + 1;
        if (*cursor == L'\0') {
            OpenFileInNewTab(directory);
            return;
        }
        while (*cursor != L'\0') {
            const std::wstring fileNamePart = cursor;
            OpenFileInNewTab(fs::path(directory) / fileNamePart);
            cursor += fileNamePart.size() + 1;
        }
        return;
    }

    OpenFileInNewTab(fileName);
}

void SetMenuState() {
    const bool hasActive = g_app.activeIndex >= 0 &&
        g_app.activeIndex < static_cast<int>(g_app.documents.size());
    HMENU menu = g_app.mainMenu;
    if (!menu) {
        return;
    }
    EnableMenuItem(menu, kIdFileSave, MF_BYCOMMAND | (hasActive ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, kIdFileSaveAs, MF_BYCOMMAND | (hasActive ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, kIdFileClose, MF_BYCOMMAND | (hasActive ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, kIdFileSaveAll, MF_BYCOMMAND | (hasActive ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, kIdFileCloseAll, MF_BYCOMMAND | (hasActive ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, kIdFileReopenClosed, MF_BYCOMMAND |
        (g_app.closedTabs.empty() ? MF_GRAYED : MF_ENABLED));
    if (g_app.themeMenu) {
        CheckMenuRadioItem(g_app.themeMenu, kIdThemeDark, kIdThemeLast,
            kIdThemeDark + static_cast<int>(g_app.theme), MF_BYCOMMAND);
    }
    CheckMenuItem(menu, kIdToolbarLineNumbers, MF_BYCOMMAND |
        (g_app.showLineNumbers ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, kIdToolbarWrap, MF_BYCOMMAND |
        (g_app.wordWrap ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, kIdViewWhitespace, MF_BYCOMMAND |
        (g_app.showWhitespace ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, kIdViewIndentGuides, MF_BYCOMMAND |
        (g_app.showIndentGuides ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, kIdToggleCompletion, MF_BYCOMMAND | (g_app.autoComplete ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, kIdViewFileTree, MF_BYCOMMAND | (g_app.fileTreeVisible ? MF_CHECKED : MF_UNCHECKED));
    EnableMenuItem(menu, kIdFileCloseFolder, MF_BYCOMMAND | (g_app.fileTreeRoot.empty() ? MF_GRAYED : MF_ENABLED));
    CheckMenuItem(menu, kIdSplitVertical, MF_BYCOMMAND | (SplitActive() && g_split.orientation == 1 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, kIdSplitHorizontal, MF_BYCOMMAND | (SplitActive() && g_split.orientation == 2 ? MF_CHECKED : MF_UNCHECKED));
    EnableMenuItem(menu, kIdSplitClose, MF_BYCOMMAND | (SplitActive() ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, kIdSplitWithNext, MF_BYCOMMAND | (g_app.documents.size() > 1 ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(menu, kIdSplitFocusOther, MF_BYCOMMAND | (SplitActive() ? MF_ENABLED : MF_GRAYED));
    if (g_app.lineSpacingMenu) {
        for (int id = kIdLineSpacingSingle; id <= kIdLineSpacingCustom; ++id) {
            CheckMenuItem(g_app.lineSpacingMenu, id, MF_BYCOMMAND | MF_UNCHECKED);
        }
        int selected = 0;
        switch (g_app.lineSpacingPercent) {
        case 100: selected = kIdLineSpacingSingle; break;
        case 115: selected = kIdLineSpacing115; break;
        case 150: selected = kIdLineSpacing150; break;
        case 200: selected = kIdLineSpacing200; break;
        default: selected = 0; break;
        }
        if (selected != 0) CheckMenuItem(g_app.lineSpacingMenu, selected, MF_BYCOMMAND | MF_CHECKED);
    }
    CheckMenuItem(menu, kIdViewLivePreview, MF_BYCOMMAND | (g_app.previewVisible ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(menu, kIdTopSpacingCustom, MF_BYCOMMAND |
        (g_app.topSpacingPixels > 0 ? MF_CHECKED : MF_UNCHECKED));
    CheckDocumentMenuItems(menu);
    CheckMenuItem(menu, kIdTogglePreview, MF_BYCOMMAND | (g_app.previewTextTools ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuRadioItem(menu, kIdOutputReplace, kIdOutputInsertBelow, kIdOutputReplace + g_app.toolOutputMode, MF_BYCOMMAND);
    CheckMenuItem(menu, kIdToggleSearchPanel, MF_BYCOMMAND | (g_app.searchPanelVisible ? MF_CHECKED : MF_UNCHECKED));
}

HMENU CreateApplicationMenu() {
    HMENU menu = CreateMenu();
    HMENU file = CreatePopupMenu();
    HMENU edit = CreatePopupMenu();
    HMENU data = CreatePopupMenu();
    HMENU batch = CreatePopupMenu();
    HMENU search = CreatePopupMenu();
    HMENU view = CreatePopupMenu();
    HMENU lineSpacing = CreatePopupMenu();
    HMENU encoding = CreatePopupMenu();
    HMENU language = CreatePopupMenu();
    HMENU run = CreatePopupMenu();
    HMENU tools = CreatePopupMenu();
    HMENU settings = CreatePopupMenu();
    HMENU theme = CreatePopupMenu();
    HMENU help = CreatePopupMenu();

    AppendMenuW(file, MF_STRING, kIdFileNew, L"新建\tCtrl+N");
    AppendMenuW(file, MF_STRING, kIdFileOpen, L"打开...\tCtrl+O");
    AppendMenuW(file, MF_STRING, kIdFileOpenFolder, L"打开文件夹...\tCtrl+Shift+O");
    AppendMenuW(file, MF_STRING, kIdFileCloseFolder, L"关闭文件夹");
    AppendMenuW(file, MF_STRING, kIdFileSave, L"保存\tCtrl+S");
    AppendMenuW(file, MF_STRING, kIdFileSaveAs, L"另存为...\tCtrl+Shift+S");
    AppendMenuW(file, MF_STRING, kIdFileSaveAll, L"保存全部\tCtrl+Alt+S");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, kIdFileRename, L"重命名...\tF2");
    AppendMenuW(file, MF_STRING, kIdFileClose, L"关闭标签\tCtrl+W");
    AppendMenuW(file, MF_STRING, kIdFileCloseAll, L"关闭全部标签\tCtrl+Shift+W");
    AppendMenuW(file, MF_STRING, kIdFileReopenClosed, L"重新打开关闭的标签\tCtrl+Shift+T");
    AppendMenuW(file, MF_STRING, kIdFileExit, L"退出");

    AppendMenuW(edit, MF_STRING, kIdEditUndo, L"撤销\tCtrl+Z");
    AppendMenuW(edit, MF_STRING, kIdEditRedo, L"重做\tCtrl+Y");
    AppendMenuW(edit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(edit, MF_STRING, kIdEditCut, L"剪切\tCtrl+X");
    AppendMenuW(edit, MF_STRING, kIdEditCopy, L"复制\tCtrl+C");
    AppendMenuW(edit, MF_STRING, kIdEditPaste, L"粘贴\tCtrl+V");
    AppendMenuW(edit, MF_STRING, kIdEditSelectAll, L"全选\tCtrl+A");
    AppendMenuW(edit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(edit, MF_STRING, kIdMultiCaretNext, L"添加下一行光标\tCtrl+Alt+Down");
    AppendMenuW(edit, MF_STRING, kIdRectangleSelection, L"矩形选择（按当前选区创建）");
    AppendMenuW(edit, MF_STRING, kIdClearMultiCaret, L"清除多光标");
    AppendMenuW(edit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(edit, MF_STRING, kIdMacroToggle, L"开始/停止宏录制");
    AppendMenuW(edit, MF_STRING, kIdMacroPlay, L"播放最近宏");
    AppendMenuW(edit, MF_STRING, kIdMacroClear, L"清除最近宏");
    AppendMenuW(edit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(edit, MF_STRING, kIdEditComplete, L"显示补全列表\tCtrl+J");
    AppendMenuW(edit, MF_SEPARATOR, 0, nullptr);
    AppendTextToolMenus(edit);
    AppendMenuW(batch, MF_STRING, kIdPrefixSuffix, L"前缀与后缀...\tCtrl+Alt+P");
    AppendMenuW(batch, MF_STRING, kIdBatchDelete, L"批量删除（按行号 / 关键词 / 字符数）...\tCtrl+Alt+D");
    AppendMenuW(batch, MF_STRING, kIdBatchInsert, L"批量插入（指定行 / 每隔 N 行 / 每行第 N 个字符）...");
    AppendMenuW(batch, MF_STRING, kIdBatchNumber, L"序号（添加 / 重新编号 / 删除）...");
    AppendMenuW(batch, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(batch, MF_STRING, kIdBatchSort, L"排序（拼音 / 数字 / 自然 / 按列 / 打乱）...");
    AppendMenuW(batch, MF_STRING, kIdBatchDedupe, L"去重（保留首次 / 末次 / 统计次数）...");
    AppendMenuW(batch, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(batch, MF_STRING, kIdBatchRename, L"批量重命名文件...");
    AppendMenuW(batch, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(batch, MF_STRING, kIdRemoveEmptyLines, L"删除空行");
    AppendMenuW(batch, MF_STRING, kIdCollapseEmptyLines, L"合并连续空行");
    AppendMenuW(batch, MF_STRING, kIdRemoveDuplicateLines, L"删除重复行");
    AppendMenuW(batch, MF_STRING, kIdTrimBoth, L"去除行首和行尾空白");
    AppendDataGeneratorMenus(data);

    AppendMenuW(search, MF_STRING, kIdToolbarFind, L"查找\tCtrl+F");
    AppendMenuW(search, MF_STRING, kIdToolbarReplace, L"替换\tCtrl+H");
    AppendMenuW(search, MF_STRING, kIdFindNext, L"查找下一个\tF3");
    AppendMenuW(search, MF_STRING, kIdFindPrevious, L"查找上一个\tShift+F3");
    AppendMenuW(search, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(search, MF_STRING, kIdSearchCurrentFile, L"在当前文件中查找...");
    AppendMenuW(search, MF_STRING, kIdSearchOpenFiles, L"在所有打开文件中查找...");
    AppendMenuW(search, MF_STRING, kIdSearchInFolder, L"在文件夹中查找...\tCtrl+Shift+F");
    AppendMenuW(search, MF_STRING, kIdReplaceInFolder, L"在文件夹中替换...\tCtrl+Shift+H");
    AppendMenuW(search, MF_STRING, kIdSearchFileNames, L"搜索文件名...");
    AppendMenuW(search, MF_STRING, kIdSearchRegex, L"正则表达式搜索...");
    AppendMenuW(search, MF_SEPARATOR, 0, nullptr);
    g_app.searchHistoryMenu = CreatePopupMenu();
    AppendMenuW(g_app.searchHistoryMenu, MF_STRING | MF_GRAYED, 0, L"（暂无搜索历史）");
    AppendMenuW(search, MF_POPUP, reinterpret_cast<UINT_PTR>(g_app.searchHistoryMenu), L"搜索历史");
    HMENU results = CreatePopupMenu();
    AppendMenuW(results, MF_STRING, kIdToggleSearchPanel, L"显示搜索面板");
    AppendMenuW(results, MF_STRING, kIdCopySearchResults, L"复制全部结果");
    AppendMenuW(results, MF_STRING, kIdExportSearchResults, L"导出搜索结果...");
    AppendMenuW(results, MF_STRING, kIdClearSearchResults, L"清空搜索结果");
    AppendMenuW(results, MF_STRING, kIdBookmarkSearchResult, L"将选中结果标记为书签");
    AppendMenuW(results, MF_STRING, kIdSearchErrorLog, L"查看错误日志");
    AppendMenuW(results, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(results, MF_STRING, kIdUndoReplaceInFiles, L"撤销上次在文件中替换...");
    AppendMenuW(search, MF_POPUP, reinterpret_cast<UINT_PTR>(results), L"搜索结果管理");
    AppendMenuW(search, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(search, MF_STRING, kIdToolbarGoto, L"跳转到行\tCtrl+G");
    AppendMenuW(view, MF_STRING, kIdToolbarLineNumbers, L"行号");
    AppendMenuW(view, MF_STRING, kIdToolbarWrap, L"自动换行");
    AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view, MF_STRING, kIdViewZoomIn, L"放大字号\tCtrl+=");
    AppendMenuW(view, MF_STRING, kIdViewZoomOut, L"缩小字号\tCtrl+-");
    AppendMenuW(view, MF_STRING, kIdViewZoomReset, L"恢复默认字号\tCtrl+0");
    AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view, MF_STRING, kIdViewLivePreview, L"Markdown/HTML 预览\tCtrl+Shift+V");
    AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view, MF_STRING, kIdViewToggleBookmark, L"切换书签\tCtrl+F2");
    AppendMenuW(view, MF_STRING, kIdViewNextBookmark, L"下一个书签\tF4");
    AppendMenuW(view, MF_STRING, kIdViewPreviousBookmark, L"上一个书签\tShift+F4");
    AppendMenuW(view, MF_STRING, kIdViewClearBookmarks, L"清除当前文档书签");
    AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view, MF_STRING, kIdViewWhitespace, L"显示空格和制表符");
    AppendMenuW(view, MF_STRING, kIdViewIndentGuides, L"显示缩进参考线");
    AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view, MF_STRING, kIdViewFileTree, L"文件树\tCtrl+B");
    AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view, MF_STRING, kIdSplitVertical, L"左右分屏");
    AppendMenuW(view, MF_STRING, kIdSplitHorizontal, L"上下分屏");
    AppendMenuW(view, MF_STRING, kIdSplitWithNext, L"与下一个标签并排");
    AppendMenuW(view, MF_STRING, kIdSplitFocusOther, L"切换到分屏另一侧\tF6");
    AppendMenuW(view, MF_STRING, kIdSplitClose, L"关闭分屏");
    AppendMenuW(view, MF_STRING, kIdViewFoldCurrent, L"折叠/展开当前代码块");
    AppendMenuW(view, MF_STRING, kIdViewUnfoldAll, L"展开全部代码块");
    AppendMenuW(lineSpacing, MF_STRING, kIdLineSpacingSingle, L"1.0 倍");
    AppendMenuW(lineSpacing, MF_STRING, kIdLineSpacing115, L"1.15 倍");
    AppendMenuW(lineSpacing, MF_STRING, kIdLineSpacing150, L"1.5 倍");
    AppendMenuW(lineSpacing, MF_STRING, kIdLineSpacing200, L"2.0 倍");
    AppendMenuW(lineSpacing, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(lineSpacing, MF_STRING, kIdLineSpacingCustom, L"自定义...");
    g_app.lineSpacingMenu = lineSpacing;
    AppendMenuW(view, MF_POPUP, reinterpret_cast<UINT_PTR>(lineSpacing), L"行距");
    AppendMenuW(view, MF_STRING, kIdTopSpacingCustom, L"顶部间距自定义...");
    AppendEncodingItems(encoding);
    for (int index = 0; index < kLanguageCount; ++index) {
        AppendMenuW(language, MF_STRING, kIdLanguageFirst + index, kLanguageNames[index]);
    }
    AppendMenuW(run, MF_STRING, kIdToolbarRun, L"运行当前文件\tF5");
    AppendMenuW(tools, MF_STRING, kIdToggleToolbox, L"开发者工具箱\tCtrl+Shift+D");
    AppendMenuW(tools, MF_STRING, kIdInsertSymbol, L"插入特殊符号...");
    AppendMenuW(tools, MF_STRING, kIdToolbarFormat, L"格式化 JSON\tShift+Alt+F");
    AppendMenuW(tools, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(tools, MF_STRING, kIdCompareWithFile, L"比较当前文件与...");
    AppendMenuW(tools, MF_STRING, kIdCompareFiles, L"比较两个文件...");
    AppendMenuW(tools, MF_STRING, kIdCompareStructure, L"结构化比较 (JSON/CSV/YAML)...");
    AppendMenuW(tools, MF_STRING, kIdCompareFolders, L"比较文件夹...");
    AppendMenuW(tools, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(tools, MF_STRING, kIdOpenLogViewer, L"日志查看器（大文件）...");
    AppendThemeMenuItems(theme);
    g_app.themeMenu = theme;
    AppendMenuW(settings, MF_POPUP, reinterpret_cast<UINT_PTR>(theme), L"主题");
    AppendMenuW(settings, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(settings, MF_STRING, kIdToggleCompletion, L"自动补全与代码片段");
    AppendMenuW(settings, MF_STRING, kIdEditSnippets, L"编辑代码片段...");
    AppendMenuW(settings, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(settings, MF_STRING, kIdToolbarSettings, L"偏好设置...\tCtrl+,");
    AppendMenuW(settings, MF_STRING, kIdSettingsShortcuts, L"快捷键设置...\tCtrl+K");
    AppendMenuW(help, MF_STRING, kIdHelpRegex, L"正则表达式速查...");
    AppendMenuW(help, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(help, MF_STRING, kIdHelpAbout, L"关于 MCnotepad");

    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"文件(F)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(edit), L"编辑(E)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(batch), L"批量处理(B)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(data), L"数据(D)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(search), L"搜索(S)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(view), L"视图(V)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(encoding), L"编码(N)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(language), L"语言(L)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(run), L"运行(R)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(tools), L"工具(T)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(settings), L"设置(O)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(help), L"帮助(H)");
    return menu;
}

struct SessionEntry {
    std::wstring path;
    std::wstring title;
    fs::path snapshot;
    int64_t caret = 0;
    int64_t anchor = 0;
    int firstLine = 0;
    int horizontalScroll = 0;
    bool modified = false;
    bool untitled = false;
    bool pinned = false;
    bool previewOpen = false;
    std::vector<int> bookmarks;
    DocumentFormat format;
};

void LoadPersistedSession() {
    InitializeShortcutBindings();
    std::ifstream input(g_app.sessionPath, std::ios::binary);
    if (!input) {
        ApplyEditorFont();
        NewDocument();
        return;
    }

    std::stringstream buffer;
    buffer << input.rdbuf();
    std::string line;
    int activeIndex = 0;
    int persistedTheme = static_cast<int>(g_app.theme);
    int persistedLineSpacing = g_app.lineSpacingPercent;
    int persistedTopSpacing = g_app.topSpacingPixels;
    int persistedShowLineNumbers = g_app.showLineNumbers ? 1 : 0;
    int persistedWordWrap = g_app.wordWrap ? 1 : 0;
    int persistedSidebarVisible = g_app.sidebarVisible ? 1 : 0;
    int persistedFontSize = g_app.fontSize;
    int persistedDefaultFontSize = -1;  // sessions before 0.1.2: the saved size was the default
    int persistedLanguage = g_app.languageIndex;
    int persistedEncoding = g_app.encodingIndex;
    int persistedLineEnding = g_app.lineEndingIndex;
    int persistedShowWhitespace = g_app.showWhitespace ? 1 : 0;
    int persistedShowIndentGuides = g_app.showIndentGuides ? 1 : 0;
    int persistedStartup = g_app.launchAtStartup ? 1 : 0;
    int persistedCloseBehavior = static_cast<int>(g_app.closeBehavior);
    int persistedWindowCloseBehavior = static_cast<int>(g_app.windowCloseBehavior);
    int persistedMinimizeToTray = g_app.minimizeToTray ? 1 : 0;
    int persistedShowTrayIcon = g_app.showTrayIcon ? 1 : 0;
    std::wstring persistedFontFamily = g_app.fontFamily;
    std::vector<SessionEntry> entries;
    // Only a session file that was read completely may decide which recovery
    // snapshots are orphans; otherwise unsaved work would be deleted.
    bool sawHeader = false;
    size_t tabLines = 0;

    while (std::getline(buffer, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::vector<std::string> parts = SplitTabs(line);
        if (parts.empty()) {
            continue;
        }
        if (parts[0] == "MCSESSION") sawHeader = true;
        if (parts[0] == "TAB") ++tabLines;

        if (parts[0] == "ACTIVE" && parts.size() >= 2) {
            ParseInt(parts[1], activeIndex);
        } else if (parts[0] == "THEME" && parts.size() >= 2) {
            ParseInt(parts[1], persistedTheme);
        } else if (parts[0] == "FILETREE" && parts.size() >= 3) {
            int visible = 0, treeWidth = g_app.fileTreeWidth;
            ParseInt(parts[1], visible);
            ParseInt(parts[2], treeWidth);
            g_app.fileTreeVisible = visible != 0;
            g_app.fileTreeWidth = std::clamp(treeWidth, 140, 700);
            if (parts.size() >= 4) g_app.fileTreeRoot = Utf8ToWide(HexDecode(parts[3]));
        } else if (parts[0] == "SPLIT" && parts.size() >= 2) {
            ParseInt(parts[1], g_split.percent);
            g_split.percent = std::clamp(g_split.percent, 15, 85);
        } else if (parts[0] == "COMPLETION" && parts.size() >= 2) {
            int value = 1;
            ParseInt(parts[1], value);
            g_app.autoComplete = value != 0;
        } else if (parts[0] == "LINE_SPACING" && parts.size() >= 2) {
            ParseInt(parts[1], persistedLineSpacing);
        } else if (parts[0] == "TOP_SPACING" && parts.size() >= 2) {
            ParseInt(parts[1], persistedTopSpacing);
        } else if (parts[0] == "OPTIONS" && parts.size() >= 9) {
            ParseInt(parts[1], persistedShowLineNumbers);
            ParseInt(parts[2], persistedWordWrap);
            ParseInt(parts[3], persistedSidebarVisible);
            ParseInt(parts[4], persistedFontSize);
            persistedFontFamily = Utf8ToWide(HexDecode(parts[5]));
            ParseInt(parts[6], persistedLanguage);
            ParseInt(parts[7], persistedEncoding);
            ParseInt(parts[8], persistedLineEnding);
            if (parts.size() >= 10) ParseInt(parts[9], persistedShowWhitespace);
            if (parts.size() >= 11) ParseInt(parts[10], persistedShowIndentGuides);
        } else if (parts[0] == "TOOLBOX" && parts.size() >= 5) {
            int visible = 0, width = 380, mask = 0x3FF, tool = 0;
            ParseInt(parts[1], visible);
            ParseInt(parts[2], width);
            ParseInt(parts[3], mask);
            ParseInt(parts[4], tool);
            g_app.toolboxVisible = visible != 0;
            g_app.toolboxWidth = std::clamp(width, 260, 900);
            g_app.toolboxMask = static_cast<unsigned>(mask) & 0x7FFFFFF;
            // Tools added since the session was written are shown: the symbol
            // tool (version 1) and the eight of version 2.
            int version = 0;
            if (parts.size() >= 6) ParseInt(parts[5], version);
            if (version < 1) g_app.toolboxMask |= 1u << 10;
            if (version < 2) g_app.toolboxMask |= 0xFFu << 11;
            if (version < 3) g_app.toolboxMask |= 0xFFu << 19;
            if (!g_app.toolboxMask) g_app.toolboxMask = 0x7FFFFFF;
            g_app.toolboxTool = std::clamp(tool, 0, 26);
        } else if (parts[0] == "RECENT_SYMBOLS" && parts.size() >= 2) {
            g_app.recentSymbols = Utf8ToWide(HexDecode(parts[1])).substr(0, 40);
        } else if (parts[0] == "PREVIEW" && parts.size() >= 3) {
            int autoOpen = 0, percent = 50;
            ParseInt(parts[1], autoOpen);
            ParseInt(parts[2], percent);
            g_app.previewAutoOpen = autoOpen != 0;
            g_app.previewEditorPercent = std::clamp(percent, 20, 80);
        } else if (parts[0] == "DEFAULT_FONT_SIZE" && parts.size() >= 2) {
            ParseInt(parts[1], persistedDefaultFontSize);
        } else if (parts[0] == "PREFERENCES" && parts.size() >= 3) {
            ParseInt(parts[1], persistedStartup);
            ParseInt(parts[2], persistedCloseBehavior);
            int preview = 1;
            if (parts.size() >= 4 && ParseInt(parts[3], preview)) g_app.previewTextTools = preview != 0;
            int outputMode = 1;
            if (parts.size() >= 5 && ParseInt(parts[4], outputMode)) g_app.toolOutputMode = std::clamp(outputMode, 0, 2);
            if (parts.size() >= 6) ParseInt(parts[5], persistedWindowCloseBehavior);
            if (parts.size() >= 7) ParseInt(parts[6], persistedMinimizeToTray);
            if (parts.size() >= 8) ParseInt(parts[7], persistedShowTrayIcon);
        } else if (parts[0] == "SHORTCUTS" && parts.size() >= 3) {
            // Pairs are stored as command + hex encoded UTF-8 text. Unknown
            // commands are ignored so newer session files remain compatible.
            for (size_t part = 1; part + 1 < parts.size(); part += 2) {
                int command = 0;
                if (!ParseInt(parts[part], command)) continue;
                const std::wstring text = Utf8ToWide(HexDecode(parts[part + 1]));
                for (ShortcutBinding& binding : g_shortcuts) {
                    if (binding.command == command) {
                        binding.text = text;
                        break;
                    }
                }
            }
        } else if (parts[0] == "WINDOW" && parts.size() >= 6) {
            int left = 0, top = 0, width = 0, height = 0, maximized = 0;
            if (ParseInt(parts[1], left) && ParseInt(parts[2], top) &&
                ParseInt(parts[3], width) && ParseInt(parts[4], height) && width >= 300 && height >= 200) {
                ParseInt(parts[5], maximized);
                g_app.savedWindowRect = RECT{left, top, left + width, top + height};
                g_app.savedWindowMaximized = maximized != 0;
                g_app.hasSavedWindow = true;
            }
        } else if (parts[0] == "TAB" && parts.size() >= 12) {
            SessionEntry entry;
            int sourceModified = 0;
            int untitled = 0;
            int64_t timestamp = 0;
            ParseInt64(parts[5], entry.caret);
            ParseInt64(parts[6], entry.anchor);
            ParseInt(parts[7], entry.firstLine);
            ParseInt(parts[8], entry.horizontalScroll);
            ParseInt(parts[9], sourceModified);
            ParseInt(parts[10], untitled);
            ParseInt64(parts[11], timestamp);
            entry.modified = sourceModified != 0;
            entry.untitled = untitled != 0;
            entry.format.fileTimestamp = static_cast<uint64_t>(timestamp);
            if (parts.size() >= 15) {  // per-tab format, added after 0.1.0
                ParseInt(parts[12], entry.format.encoding);
                ParseInt(parts[13], entry.format.lineEnding);
                ParseInt(parts[14], entry.format.language);
            }
            if (parts.size() >= 16 && !parts[15].empty()) {
                size_t start = 0;
                while (start < parts[15].size()) {
                    const size_t comma = parts[15].find(',', start);
                    const std::string_view token(parts[15].data() + start,
                        comma == std::string::npos ? parts[15].size() - start : comma - start);
                    int bookmark = 0;
                    if (ParseInt(token, bookmark) && bookmark > 0) entry.bookmarks.push_back(bookmark);
                    if (comma == std::string::npos) break;
                    start = comma + 1;
                }
                std::sort(entry.bookmarks.begin(), entry.bookmarks.end());
                entry.bookmarks.erase(std::unique(entry.bookmarks.begin(), entry.bookmarks.end()), entry.bookmarks.end());
            }
            if (parts.size() >= 17) {
                int pinned = 0;
                ParseInt(parts[16], pinned);
                entry.pinned = pinned != 0;
            }
            if (parts.size() >= 18) {
                int preview = 0;
                ParseInt(parts[17], preview);
                entry.previewOpen = preview != 0;
            }
            entry.path = Utf8ToWide(HexDecode(parts[2]));
            entry.title = Utf8ToWide(HexDecode(parts[3]));
            entry.snapshot = fs::path(Utf8ToWide(HexDecode(parts[4])));
            entries.push_back(std::move(entry));
        }
    }
    const bool sessionComplete = sawHeader && tabLines == entries.size();
    if (!sessionComplete) {
        // Keep the unreadable file for inspection; the next save replaces session.dat.
        std::error_code copyError;
        fs::copy_file(g_app.sessionPath, fs::path(g_app.sessionPath).replace_extension(L".broken"),
            fs::copy_options::overwrite_existing, copyError);
    }

    g_app.theme = static_cast<ThemeKind>(std::clamp(persistedTheme, 0, kThemeCount - 1));
    g_app.lineSpacingPercent = std::clamp(persistedLineSpacing, 50, 300);
    g_app.topSpacingPixels = std::clamp(persistedTopSpacing, 0, 40);
    g_app.showLineNumbers = persistedShowLineNumbers != 0;
    g_app.wordWrap = persistedWordWrap != 0;
    g_app.showWhitespace = persistedShowWhitespace != 0;
    g_app.showIndentGuides = persistedShowIndentGuides != 0;
    g_app.sidebarVisible = false;
    // Every start uses the default size; zooming lasts for the session.
    g_app.defaultFontSize = std::clamp(persistedDefaultFontSize > 0 ? persistedDefaultFontSize : persistedFontSize, 8, 48);
    g_app.fontSize = g_app.defaultFontSize;
    if (!persistedFontFamily.empty()) g_app.fontFamily = persistedFontFamily;
    // Fonts offered before 0.1.2 were system fonts; move them to the bundled default.
    for (const wchar_t* old : {L"Consolas", L"Cascadia Mono", L"Microsoft YaHei Mono", L"Courier New"}) {
        if (g_app.fontFamily == old && IsBundledFont(L"JetBrains Mono")) g_app.fontFamily = L"JetBrains Mono";
    }
    g_app.languageIndex = std::clamp(persistedLanguage, 0, kLanguageCount - 1);
    g_app.encodingIndex = std::clamp(persistedEncoding, 0, kEncodingCount - 1);
    g_app.lineEndingIndex = std::clamp(persistedLineEnding, 0, kLineEndingCount - 1);
    g_app.launchAtStartup = persistedStartup != 0;
    g_app.closeBehavior = static_cast<CloseBehavior>(std::clamp(persistedCloseBehavior, 0, 2));
    g_app.windowCloseBehavior = static_cast<WindowCloseBehavior>(std::clamp(persistedWindowCloseBehavior, 0, 2));
    g_app.minimizeToTray = persistedMinimizeToTray != 0;
    g_app.showTrayIcon = persistedShowTrayIcon != 0;

    // Font and theme first, so every editor below is created with them.
    ApplyEditorFont();
    ApplyThemeToEditors(false);

    g_app.loading = true;
    constexpr uintmax_t kDeferredLoadBytes = 2ull << 20;
    for (SessionEntry& entry : entries) {
        std::wstring text;
        bool haveText = false;
        std::error_code error;
        const bool hasFile = !entry.untitled && !entry.path.empty() && fs::exists(entry.path, error);
        // Large tabs are read when first shown (the active one right after the
        // window appears), so one big file no longer stalls every start.
        {
            const bool fromFile = !entry.modified && hasFile;
            const fs::path source = fromFile ? fs::path(entry.path) : fs::path(entry.snapshot);
            std::error_code sizeError;
            const uintmax_t bytes = source.empty() ? 0 : fs::file_size(source, sizeError);
            if (!sizeError && bytes >= kDeferredLoadBytes && entry.format.encoding >= 0 && entry.format.lineEnding >= 0) {
                const int index = CreateDocument(entry.path, entry.title, {}, entry.untitled,
                    entry.modified, entry.caret, entry.anchor, entry.firstLine, &entry.snapshot, entry.format);
                if (index >= 0) {
                    TabDocument& created = g_app.documents[static_cast<size_t>(index)];
                    created.horizontalScroll = entry.horizontalScroll;
                    created.pinned = entry.pinned;
                    created.previewOpen = entry.previewOpen;
                    created.bookmarks = std::move(entry.bookmarks);
                    created.deferredLoad = true;
                    created.deferredFromFile = fromFile;
                    created.deferredSource = source;
                    if (fromFile) created.fileTimestamp = FileTimestamp(source);
                    // The snapshot must stay where the session says, or there is nothing to read later.
                    if (!fromFile && !SamePath(created.snapshotPath, entry.snapshot)) {
                        LoadDeferredDocument(created);
                        created.recoveryDirty = true;
                    }
                }
                continue;
            }
        }
        if (!entry.modified && hasFile) {
            // Nothing unsaved: the file on disk is the truth (it may have been
            // edited elsewhere since last time). Re-detect its format too.
            int encoding = 0;
            int lineEnding = 0;
            if (ReadTextFile(entry.path, text, &encoding, &lineEnding)) {
                haveText = true;
                entry.format.encoding = encoding;
                entry.format.lineEnding = lineEnding;
                entry.format.fileTimestamp = FileTimestamp(entry.path);
            }
        }
        if (!haveText && !entry.snapshot.empty() && fs::exists(entry.snapshot, error)) {
            haveText = ReadTextFile(entry.snapshot, text);
        }
        if (!haveText && hasFile) {
            int encoding = 0;
            int lineEnding = 0;
            if (ReadTextFile(entry.path, text, &encoding, &lineEnding)) {
                if (entry.format.encoding < 0) entry.format.encoding = encoding;
                if (entry.format.lineEnding < 0) entry.format.lineEnding = lineEnding;
                entry.format.fileTimestamp = FileTimestamp(entry.path);
            }
        }
        // Old sessions have no per-tab format: guess it from the file itself.
        if ((entry.format.encoding < 0 || entry.format.lineEnding < 0) && hasFile) {
            std::wstring ignored;
            int encoding = 0;
            int lineEnding = 0;
            if (ReadTextFile(entry.path, ignored, &encoding, &lineEnding)) {
                if (entry.format.encoding < 0) entry.format.encoding = encoding;
                if (entry.format.lineEnding < 0) entry.format.lineEnding = lineEnding;
            }
        }

        if (HasNulCharacter(text)) continue;  // file is no longer text; leave it untouched on disk
        const int index = CreateDocument(entry.path, entry.title, std::move(text), entry.untitled,
            entry.modified, entry.caret, entry.anchor, entry.firstLine, &entry.snapshot, entry.format);
        if (index >= 0) {
            TabDocument& created = g_app.documents[static_cast<size_t>(index)];
            created.horizontalScroll = entry.horizontalScroll;
            created.pinned = entry.pinned;
            created.previewOpen = entry.previewOpen;
            created.bookmarks = std::move(entry.bookmarks);
            NormalizeBookmarks(created);
            // A tab that had to get a fresh snapshot (missing or shared by an
            // earlier tab in an old session) must write it on the next autosave.
            created.recoveryDirty = !SamePath(created.snapshotPath, entry.snapshot);
        }
    }
    g_app.loading = false;
    if (sessionComplete) RemoveOrphanSnapshots();
    LayoutChildren(g_app.window);

    if (g_app.documents.empty()) {
        NewDocument();
        return;
    }

    SelectTab(std::clamp(activeIndex, 0, static_cast<int>(g_app.documents.size()) - 1));
    g_app.stateDirty = false;
}

void InitializeStorage() {
    g_app.dataDirectory = GetDataDirectory();
    g_app.recoveryDirectory = g_app.dataDirectory / L"recovery";
    g_app.sessionPath = g_app.dataDirectory / L"session.dat";
    g_app.runningMarkerPath = g_app.dataDirectory / L"running.lock";

    EnsureDirectory(g_app.dataDirectory);
    EnsureDirectory(g_app.recoveryDirectory);
    g_app.launchAtStartup = IsStartupRegistrationEnabled();
    g_app.previousRunWasUnclean = fs::exists(g_app.runningMarkerPath);
    CreateRunningMarker();
}

void CompareFiles(const std::wstring& leftPath, const std::wstring& rightPath, bool structure = false);
void CompareFolderPaths(const std::wstring& left, const std::wstring& right);
bool OpenLogViewer(const std::wstring& path);

void OpenCommandLineFiles() {
    int argumentCount = 0;
    LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
    if (arguments == nullptr) {
        return;
    }

    // Paths are made absolute now: the file dialogs change the current
    // directory, and a relative path saved later would land somewhere else.
    const auto absolute = [](const std::wstring& path) {
        std::error_code error;
        const fs::path full = fs::absolute(fs::path(path), error);
        return error ? path : full.lexically_normal().wstring();
    };
    for (int index = 1; index < argumentCount; ++index) {
        const std::wstring argument = arguments[index];
        if (argument == L"--new-instance" || argument == L"--portable") {
            continue;
        }
        if (argument == L"--log" && index + 1 < argumentCount) {
            OpenLogViewer(fs::absolute(fs::path(arguments[++index])).wstring());
            continue;
        }
        if ((argument == L"--diff" || argument == L"--diff-struct") && index + 2 < argumentCount) {
            const std::wstring left = absolute(arguments[index + 1]), right = absolute(arguments[index + 2]);
            index += 2;
            std::error_code error;
            if (fs::is_directory(left, error) && fs::is_directory(right, error)) CompareFolderPaths(left, right);
            else CompareFiles(left, right, argument == L"--diff-struct");
            continue;
        }
        if (!argument.empty() && argument[0] != L'-') {
            // A folder opens in the file tree.
            std::error_code error;
            if (fs::is_directory(absolute(argument), error)) {
                ShowFileTree(true);
                FileTreeSetRoot(absolute(argument));
                continue;
            }
            OpenFileInNewTab(fs::path(absolute(argument)));
        }
    }
    LocalFree(arguments);
}

HWND ActiveEditor() {
    if (g_app.activeIndex < 0 || g_app.activeIndex >= static_cast<int>(g_app.documents.size())) return nullptr;
    return g_app.documents[static_cast<size_t>(g_app.activeIndex)].editor;
}

void ReportNotFound(const wchar_t* needle) {
    const std::wstring message = L"找不到“" + std::wstring(needle) + L"”";
    MessageBoxW(g_app.findDialog ? g_app.findDialog : g_app.window, message.c_str(), kWindowTitle, MB_ICONINFORMATION);
}

