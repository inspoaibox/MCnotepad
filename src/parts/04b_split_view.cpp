// ===========================================================================
// Split view: two editors in the editor area, side by side or stacked.
//
// Two ways of filling the second pane:
//  - the same file (the default): a second Scintilla view on the active
//    tab's document. Both views edit one text with one undo history; the
//    view follows the active tab.
//  - another tab: that tab's own editor stays visible next to the active
//    one. Clicking into it makes it the active tab, so every command keeps
//    working on the editor that has the focus.
// ===========================================================================

struct SplitState {
    int orientation = 0;        // 0 off, 1 side by side, 2 stacked
    HWND mirror = nullptr;      // second view of the active document
    HWND other = nullptr;       // the other tab's editor (two-tab split)
    bool activeSecond = false;  // two-tab split: the active tab is in the second pane
    bool mirrorFocused = false; // same-file split: the second view had the focus last
    int percent = 50;           // size of the first pane
    RECT first{}, second{}, gap{};
    bool dragging = false;
    WNDPROC mirrorProc = nullptr;
};
SplitState g_split;

constexpr UINT kMessageSplitFocus = WM_APP + 7;  // lParam: the other pane's editor got the focus

bool SplitActive() { return g_split.orientation != 0 && (g_split.mirror || g_split.other); }
bool IsSplitMirror(HWND editor) { return editor != nullptr && editor == g_split.mirror; }

HWND SplitActiveEditor() {
    return g_app.activeIndex >= 0 && g_app.activeIndex < static_cast<int>(g_app.documents.size())
        ? g_app.documents[static_cast<size_t>(g_app.activeIndex)].editor : nullptr;
}

// View settings are per Scintilla view: the mirror takes the active editor's.
void SplitSyncMirror() {
    HWND mirror = g_split.mirror, editor = SplitActiveEditor();
    if (!mirror || !IsScintillaEditor(editor)) return;
    const sptr_t document = Sci(editor, SCI_GETDOCPOINTER);
    if (Sci(mirror, SCI_GETDOCPOINTER) != document) {
        Sci(mirror, SCI_SETDOCPOINTER, 0, document);
        Sci(mirror, SCI_SETFIRSTVISIBLELINE, Sci(editor, SCI_GETFIRSTVISIBLELINE));
        Sci(mirror, SCI_SETEMPTYSELECTION, Sci(editor, SCI_GETCURRENTPOS));
    }
    for (int margin = 0; margin < 3; ++margin) Sci(mirror, SCI_SETMARGINWIDTHN, margin, Sci(editor, SCI_GETMARGINWIDTHN, margin));
    Sci(mirror, SCI_SETWRAPMODE, Sci(editor, SCI_GETWRAPMODE));
    Sci(mirror, SCI_SETHSCROLLBAR, Sci(editor, SCI_GETHSCROLLBAR));
    Sci(mirror, SCI_SETEXTRAASCENT, Sci(editor, SCI_GETEXTRAASCENT));
    Sci(mirror, SCI_SETEXTRADESCENT, Sci(editor, SCI_GETEXTRADESCENT));
    Sci(mirror, SCI_SETTABWIDTH, Sci(editor, SCI_GETTABWIDTH));
    Sci(mirror, SCI_SETUSETABS, Sci(editor, SCI_GETUSETABS));
    Sci(mirror, SCI_SETREADONLY, Sci(editor, SCI_GETREADONLY));
    // A new font size or whitespace setting: take the styles again.
    if (Sci(mirror, SCI_STYLEGETSIZEFRACTIONAL, STYLE_DEFAULT) != Sci(editor, SCI_STYLEGETSIZEFRACTIONAL, STYLE_DEFAULT) ||
        Sci(mirror, SCI_GETVIEWWS) != Sci(editor, SCI_GETVIEWWS) || Sci(mirror, SCI_GETINDENTATIONGUIDES) != Sci(editor, SCI_GETINDENTATIONGUIDES)) {
        ApplyScintillaStyles(mirror);
    }
}

void SplitApplyTheme() {
    if (g_split.mirror) ApplyEditorTheme(g_split.mirror);
}

void SplitMirrorMenu(HWND mirror, POINT screen) {
    if (screen.x == -1 && screen.y == -1) {
        RECT rect{};
        GetWindowRect(mirror, &rect);
        screen = POINT{rect.left + Scale(40), rect.top + Scale(40)};
    }
    const bool selection = Sci(mirror, SCI_GETSELECTIONEMPTY) == 0;
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING | (Sci(mirror, SCI_CANUNDO) ? 0 : MF_GRAYED), 1, L"撤销\tCtrl+Z");
    AppendMenuW(menu, MF_STRING | (Sci(mirror, SCI_CANREDO) ? 0 : MF_GRAYED), 2, L"重做\tCtrl+Y");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (selection ? 0 : MF_GRAYED), 3, L"剪切\tCtrl+X");
    AppendMenuW(menu, MF_STRING | (selection ? 0 : MF_GRAYED), 4, L"复制\tCtrl+C");
    AppendMenuW(menu, MF_STRING | (Sci(mirror, SCI_CANPASTE) ? 0 : MF_GRAYED), 5, L"粘贴\tCtrl+V");
    AppendMenuW(menu, MF_STRING, 6, L"全选\tCtrl+A");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 7, L"关闭分屏");
    const int command = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screen.x, screen.y, g_app.window, nullptr);
    DestroyMenu(menu);
    switch (command) {
    case 1: Sci(mirror, SCI_UNDO); break;
    case 2: Sci(mirror, SCI_REDO); break;
    case 3: Sci(mirror, SCI_CUT); break;
    case 4: Sci(mirror, SCI_COPY); break;
    case 5: Sci(mirror, SCI_PASTE); break;
    case 6: Sci(mirror, SCI_SELECTALL); break;
    case 7: PostMessageW(g_app.window, WM_COMMAND, kIdSplitClose, 0); break;
    default: break;
    }
}

LRESULT CALLBACK SplitMirrorProc(HWND mirror, UINT message, WPARAM wParam, LPARAM lParam) {
    const WNDPROC previous = g_split.mirrorProc;
    if (message == WM_SETFOCUS) g_split.mirrorFocused = true;
    if (message == WM_KEYDOWN || message == WM_CHAR) {
        if (CompletionHandleKey(mirror, message, wParam) == 1) return 0;
    }
    if (message == WM_CONTEXTMENU) {
        SplitMirrorMenu(mirror, POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
        return 0;
    }
    return previous ? CallWindowProcW(previous, mirror, message, wParam, lParam) : DefWindowProcW(mirror, message, wParam, lParam);
}

// A new line in the mirror starts with the indent of the line above
// (the main editor's smart indent does more; this keeps typing natural).
void SplitMirrorCharAdded(HWND mirror, int character) {
    if (character != '\r' && character != '\n') return;
    const Sci_Position line = Sci(mirror, SCI_LINEFROMPOSITION, Sci(mirror, SCI_GETCURRENTPOS));
    if (line <= 0) return;
    const sptr_t indent = Sci(mirror, SCI_GETLINEINDENTATION, line - 1);
    if (indent <= 0) return;
    Sci(mirror, SCI_SETLINEINDENTATION, line, indent);
    Sci(mirror, SCI_GOTOPOS, Sci(mirror, SCI_GETLINEINDENTPOSITION, line));
}

void SplitMirrorMarginClick(HWND mirror, Sci_Position position, int margin) {
    const Sci_Position line = Sci(mirror, SCI_LINEFROMPOSITION, position);
    if (margin == 2 && (Sci(mirror, SCI_GETFOLDLEVEL, line) & SC_FOLDLEVELHEADERFLAG) != 0) Sci(mirror, SCI_TOGGLEFOLD, line);
}

void SplitDestroyMirror() {
    if (!g_split.mirror) return;
    HWND mirror = g_split.mirror;
    g_split.mirror = nullptr;
    CompletionEditorClosed(mirror);
    const bool focused = GetFocus() == mirror;
    DestroyWindow(mirror);
    g_sciEditors.erase(mirror);
    if (focused) if (HWND editor = SplitActiveEditor()) SetFocus(editor);
}

bool SplitCreateMirror() {
    if (g_split.mirror) return true;
    if (!IsScintillaEditor(SplitActiveEditor())) return false;
    HWND mirror = CreateScintillaEditor(g_app.window, g_app.instance);
    if (!mirror) return false;
    g_split.mirrorProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(mirror, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(Guarded<SplitMirrorProc>)));
    g_split.mirror = mirror;
    g_split.mirrorFocused = false;
    ApplyEditorTheme(mirror);
    SplitSyncMirror();
    return true;
}

void SplitClose() {
    const bool wasActive = SplitActive();
    SplitDestroyMirror();
    if (g_split.other && IsWindow(g_split.other)) ShowWindow(g_split.other, SW_HIDE);
    g_split.other = nullptr;
    g_split.activeSecond = false;
    g_split.orientation = 0;
    g_split.dragging = false;
    if (wasActive && g_app.window) {
        LayoutChildren(g_app.window);
        InvalidateRect(g_app.window, nullptr, TRUE);
    }
}

// 视图 → 左右分屏 / 上下分屏: off -> the same file in two panes; the same
// command again closes the split, the other one turns it.
void SplitToggle(int orientation) {
    if (SplitActive() && g_split.orientation == orientation) { SplitClose(); return; }
    if (!SplitActive()) {
        if (!SplitCreateMirror()) { ShowNotice(L"当前标签不支持分屏"); return; }
    }
    g_split.orientation = orientation;
    LayoutChildren(g_app.window);
    InvalidateRect(g_app.window, nullptr, TRUE);
}

// Tab menu → 在分屏另一侧打开: that tab next to the active one.
void SplitShowTab(int index) {
    if (index < 0 || index >= static_cast<int>(g_app.documents.size()) || index == g_app.activeIndex) return;
    HWND editor = g_app.documents[static_cast<size_t>(index)].editor;
    if (!IsScintillaEditor(editor) || !IsScintillaEditor(SplitActiveEditor())) { ShowNotice(L"这个标签不支持分屏"); return; }
    SplitDestroyMirror();
    if (g_split.other && g_split.other != editor && IsWindow(g_split.other)) ShowWindow(g_split.other, SW_HIDE);
    TabDocument& document = g_app.documents[static_cast<size_t>(index)];
    if (document.deferredLoad) LoadDeferredDocument(document);
    g_split.other = editor;
    g_split.activeSecond = false;
    if (g_split.orientation == 0) g_split.orientation = 1;
    LayoutChildren(g_app.window);
    ShowWindow(editor, SW_SHOW);
    SyntaxColorVisible(document, true);
    InvalidateRect(g_app.window, nullptr, TRUE);
}

// F6: the caret moves to the other pane.
void SplitFocusOther() {
    if (!SplitActive()) return;
    if (g_split.mirror) SetFocus(GetFocus() == g_split.mirror ? SplitActiveEditor() : g_split.mirror);
    else if (g_split.other) SetFocus(g_split.other);  // becomes the active tab (kMessageSplitFocus)
}

// A tab is about to close.
void SplitDocumentClosing(HWND editor) {
    if (g_split.other == editor) {
        g_split.other = nullptr;
        g_split.orientation = 0;
        g_split.activeSecond = false;
    }
}

// Called by SelectTab before it switches. True: the tab being selected is the
// one already visible in the other pane, so the two only swap roles and the
// previous editor stays where it is.
bool SplitSwapOnSelect(HWND previous, HWND next) {
    if (!g_split.other || next != g_split.other) return false;
    if (!previous || previous == next || !IsWindow(previous)) {
        // The active tab went away: the other pane's tab is all that is left.
        g_split.other = nullptr;
        g_split.orientation = 0;
        g_split.activeSecond = false;
        return false;
    }
    g_split.other = previous;
    g_split.activeSecond = !g_split.activeSecond;
    return true;
}

// Called by SelectTab when another tab is selected while one file is shown in
// both panes. The pane that was used last takes the new tab; the other keeps
// the file it shows, now as that tab's own editor. True: `previous` stays visible.
bool SplitKeepPrevious(HWND previous, HWND next) {
    if (!g_split.mirror || !previous || previous == next || !IsWindow(previous)) return false;
    if (!IsScintillaEditor(previous) || !IsScintillaEditor(next)) return false;
    const bool newInSecond = g_split.mirrorFocused;
    if (!newInSecond) {
        // The file stays in the second pane: show it where the second view was.
        const sptr_t line = Sci(g_split.mirror, SCI_GETFIRSTVISIBLELINE);
        const sptr_t anchor = Sci(g_split.mirror, SCI_GETANCHOR), caret = Sci(g_split.mirror, SCI_GETCURRENTPOS);
        Sci(previous, SCI_SETSEL, anchor, caret);
        Sci(previous, SCI_SETFIRSTVISIBLELINE, line);
    }
    SplitDestroyMirror();
    g_split.other = previous;
    g_split.activeSecond = newInSecond;
    return true;
}

// Splits `area` (the whole editor area) and returns the active editor's part.
RECT SplitLayout(const RECT& area) {
    if (g_split.other && !IsWindow(g_split.other)) { g_split.other = nullptr; g_split.orientation = 0; }
    if (!SplitActive()) {
        g_split.first = g_split.second = g_split.gap = RECT{};
        return area;
    }
    const int gap = Scale(5);
    const int percent = std::clamp(g_split.percent, 15, 85);
    RECT first = area, second = area;
    if (g_split.orientation == 1) {
        const int width = area.right - area.left;
        first.right = area.left + std::max(0, (width - gap) * percent / 100);
        second.left = std::min(area.right, first.right + gap);
        g_split.gap = RECT{first.right, area.top, second.left, area.bottom};
    } else {
        const int height = area.bottom - area.top;
        first.bottom = area.top + std::max(0, (height - gap) * percent / 100);
        second.top = std::min(area.bottom, first.bottom + gap);
        g_split.gap = RECT{area.left, first.bottom, area.right, second.top};
    }
    g_split.first = first;
    g_split.second = second;
    const bool activeSecond = g_split.other != nullptr && g_split.activeSecond;
    const RECT& active = activeSecond ? second : first;
    const RECT& rest = activeSecond ? first : second;
    HWND pane = g_split.mirror ? g_split.mirror : g_split.other;
    if (g_split.mirror) SplitSyncMirror();
    MoveWindow(pane, rest.left, rest.top, rest.right - rest.left, rest.bottom - rest.top, TRUE);
    ShowWindow(pane, SW_SHOW);
    return active;
}

// The bar between the panes drags to resize. True: the message was used.
bool SplitHandleMouse(HWND window, UINT message, LPARAM lParam, LRESULT& result) {
    if (!SplitActive() && !g_split.dragging) return false;
    POINT point{};
    GetCursorPos(&point);
    ScreenToClient(window, &point);
    const bool over = PtInRect(&g_split.gap, point) != 0;
    switch (message) {
    case WM_SETCURSOR:
        if (LOWORD(lParam) != HTCLIENT || (!over && !g_split.dragging)) return false;
        SetCursor(LoadCursorW(nullptr, g_split.orientation == 1 ? IDC_SIZEWE : IDC_SIZENS));
        result = TRUE;
        return true;
    case WM_LBUTTONDOWN:
        if (!over) return false;
        g_split.dragging = true;
        SetCapture(window);
        result = 0;
        return true;
    case WM_MOUSEMOVE: {
        if (!g_split.dragging) return false;
        const int start = g_split.orientation == 1 ? g_split.first.left : g_split.first.top;
        const int end = g_split.orientation == 1 ? g_split.second.right : g_split.second.bottom;
        const int at = g_split.orientation == 1 ? point.x : point.y;
        if (end > start) {
            const int percent = std::clamp(MulDiv(at - start, 100, end - start), 15, 85);
            if (percent != g_split.percent) {
                g_split.percent = percent;
                LayoutChildren(window);
                InvalidateRect(window, &g_split.gap, TRUE);
            }
        }
        result = 0;
        return true;
    }
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        if (!g_split.dragging) return false;
        g_split.dragging = false;
        if (message == WM_LBUTTONUP) ReleaseCapture();
        g_app.stateDirty = true;
        result = 0;
        return true;
    case WM_LBUTTONDBLCLK:
        if (!over) return false;
        g_split.percent = 50;
        LayoutChildren(window);
        result = 0;
        return true;
    default:
        return false;
    }
}
