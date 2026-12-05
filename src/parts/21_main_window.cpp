// Keys for the compare window: F8 / Shift+F8 next/previous difference,
// Ctrl+S saves the changed sides, F5 refreshes.
bool ToolWindowKey(HWND root, WPARAM key) {
    wchar_t klass[64]{};
    GetClassNameW(root, klass, 64);
    const bool shift = GetKeyState(VK_SHIFT) < 0, control = GetKeyState(VK_CONTROL) < 0;
    if (wcscmp(klass, L"MCnotepadCompare") == 0) {
        auto* compare = reinterpret_cast<CompareWindow*>(GetWindowLongPtrW(root, GWLP_USERDATA));
        if (!compare) return false;
        if (key == VK_F8 || key == VK_F7) { GoToHunk(*compare, compare->current + ((key == VK_F7 || shift) ? -1 : 1)); return true; }
        if (key == VK_F5) { SendMessageW(root, WM_COMMAND, kCmpRefresh, 0); return true; }
        if (control && key == 'S') {
            for (int s = 0; s < 2; ++s) if (compare->sides[s].dirty) SaveCompareSide(*compare, s);
            return true;
        }
    }
    if (wcscmp(klass, L"MCnotepadLog") == 0) return LogViewerKey(root, key);
    if (wcscmp(klass, L"MCnotepadFolderCompare") == 0 && key == VK_F5) {
        SendMessageW(root, WM_COMMAND, kFolderRefresh, 0);
        return true;
    }
    return false;
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (g_app.findReplaceMessage != 0 && message == g_app.findReplaceMessage) {
        HandleFindReplaceMessage(lParam);
        return 0;
    }
    if (message == kMessageSplitFocus) {
        HWND focused = reinterpret_cast<HWND>(lParam);
        if (focused == g_split.other && GetFocus() == focused) {
            const int index = IndexOfEditor(focused);
            if (index >= 0) SelectTab(index);
        }
        return 0;
    }
    if (message == WM_SETCURSOR || message == WM_LBUTTONDOWN || message == WM_MOUSEMOVE || message == WM_LBUTTONUP ||
        message == WM_CAPTURECHANGED || message == WM_LBUTTONDBLCLK) {
        LRESULT result = 0;
        if (SplitHandleMouse(window, message, lParam, result)) return result;
    }
    switch (message) {
    case WM_CREATE: {
        g_app.window = window;
        SetPropW(window, kDataKeyProperty, reinterpret_cast<HANDLE>(DataDirectoryKey()));
        g_app.mainMenu = CreateApplicationMenu();
        g_app.dpi = GetDpiForWindow(window);
        CreateUiFonts();
        GdiplusStartupInput gdiplusInput;
        GdiplusStartup(&g_app.gdiplusToken, &gdiplusInput, nullptr);
        LoadToolbarIconImages();
        g_app.editorBrush = CreateSolidBrush(CurrentPalette().editorBackground);
        g_app.toolbarBrush = CreateSolidBrush(CurrentPalette().toolbarBackground);
        g_app.sidebarBrush = CreateSolidBrush(CurrentPalette().panelBackground);
        g_app.windowBrush = CreateSolidBrush(CurrentPalette().windowBackground);
        g_app.controlBrush = CreateSolidBrush(CurrentPalette().controlBackground);
        g_app.statusBrush = CreateSolidBrush(CurrentPalette().statusBackground);

        CreateChrome(window);
        g_app.gutter = CreateWindowExW(0, L"MCGutter", nullptr,
            WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, window, nullptr, g_app.instance, nullptr);
        g_app.sidebarVisible = false;
        LoadLibraryW(L"Msftedit.dll");
        LoadPersistedSession();
        g_app.darkTheme = ThemeIsDark(g_app.theme);
        ApplyWindowFrameTheme(window);
        ApplyMenuColorMode();
        LoadSearchState();
        if (g_app.searchPanelVisible) EnsureSearchPanel();
        RefreshChrome();
        LayoutChildren(window);
        SetMenuState();
        SetTimer(window, kTimerAutosave, 2000, nullptr);

        return 0;
    }
    case WM_SIZE:
        LayoutChildren(window);
        if (wParam == SIZE_MINIMIZED && g_app.minimizeToTray && !g_app.closing) {
            HideMainWindowToTray();
        }
        return 0;
    case WM_TIMER:
        if (wParam == kTimerAutosave) {
            if (g_app.stateDirty) {
                PersistAll(false);
            }
            UpdateStatusBar();
        } else if (wParam == kTimerPreview) {
            KillTimer(window, kTimerPreview);
            RenderPreview(false);
        } else if (wParam == kTimerHighlight) {
            KillTimer(window, kTimerHighlight);
            if (const TabDocument* document = ActiveDocument()) {
                // Never reformat RichEdit while an IME owns a composition
                // range.  TOM formatting during composition makes Windows'
                // candidate window and caret flicker or jump. WM_IME_ENDCOMPOSITION
                // schedules this refresh again after the committed text is in place.
                if (!IsEditorImeComposing(document->editor)) HighlightDocument(*document);
            }
        }
        return 0;
    case kMessageTrayIcon: {
        // Legacy shells pass the icon ID in wParam and the mouse event in
        // lParam. NOTIFYICON_VERSION_4 packs the event in LOWORD(lParam),
        // the icon ID in HIWORD(lParam), and uses wParam for coordinates.
        UINT trayEvent = 0;
        if (HIWORD(lParam) == kTrayIconId) {
            trayEvent = LOWORD(lParam);
        } else if (static_cast<UINT>(wParam) == kTrayIconId) {
            trayEvent = static_cast<UINT>(lParam);
        } else {
            return 0;
        }
        if (trayEvent == WM_LBUTTONDBLCLK || trayEvent == NIN_SELECT || trayEvent == NIN_KEYSELECT) {
            RestoreMainWindowFromTray();
            return 0;
        }
        // With NOTIFYICON_VERSION_4 Windows reports a tray right-click as
        // WM_CONTEXTMENU. Older shells use WM_RBUTTONUP, so accept both.
        if (trayEvent == WM_CONTEXTMENU || trayEvent == WM_RBUTTONUP) {
            HMENU trayMenu = CreatePopupMenu();
            AppendMenuW(trayMenu, MF_STRING, kIdTrayShow, L"显示 MCnotepad");
            AppendMenuW(trayMenu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(trayMenu, MF_STRING, kIdTrayExit, L"退出软件");
            POINT point{};
            GetCursorPos(&point);
            SetForegroundWindow(window);
            // Return the selected command directly. This remains reliable
            // while the main window is hidden, where routing WM_COMMAND back
            // through the owner window can be swallowed by some shells.
            const UINT command = TrackPopupMenu(trayMenu,
                TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_RETURNCMD | TPM_NONOTIFY,
                point.x, point.y, 0, window, nullptr);
            DestroyMenu(trayMenu);
            PostMessageW(window, WM_NULL, 0, 0);
            if (command == kIdTrayShow) {
                RestoreMainWindowFromTray();
            } else if (command == kIdTrayExit) {
                g_app.windowCloseBehavior = WindowCloseBehavior::Exit;
                HandleMainWindowClose(true);
            }
            return 0;
        }
        return 0;
    }
    case WM_COMMAND: {
        const int command = LOWORD(wParam);
        const int notification = HIWORD(wParam);
        HWND source = reinterpret_cast<HWND>(lParam);
        RecordMacroCommand(static_cast<UINT>(command));
        if (command == kIdTrayShow) {
            RestoreMainWindowFromTray();
            return 0;
        }
        if (command == kIdTrayExit) {
            g_app.windowCloseBehavior = WindowCloseBehavior::Exit;
            HandleMainWindowClose(true);
            return 0;
        }
        if (notification == EN_CHANGE && source != nullptr && !g_app.loading) {
            for (size_t index = 0; index < g_app.documents.size(); ++index) {
                if (g_app.documents[index].editor == source) {
                    TabDocument& edited = g_app.documents[index];
                    CHARRANGE caret{};
                    SendMessageW(source, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&caret));
                    const LONG length = EditorTextLength(source);
                    if (edited.largeFileMode && length != edited.textLength) {
                        // Large file: a change of length is certainly an edit, so
                        // skip copying and hashing megabytes per keystroke (80+ ms
                        // at 20 MB). textHash only has to change, to invalidate
                        // caches keyed on it; lines come from RichEdit's paragraphs.
                        static uint64_t editCounter = 0;
                        edited.textHash = (edited.textHash ^ (++editCounter * 0x9E3779B97F4A7C15ull)) * 0x100000001B3ull | 1;
                        edited.textLength = length;
                        if (!edited.bookmarks.empty() || LargeDocumentLinesAreFast(edited)) {
                            // Line counts are only needed to move bookmarks; cheap without word wrap.
                            if (edited.logicalLineCount < 0) DocumentLineCount(edited);
                            ShiftBookmarksForEdit(edited, LargeDocumentLineOf(edited, length),
                                LargeDocumentLineOf(edited, std::max<LONG>(0, caret.cpMin)));
                        } else {
                            edited.logicalLineCount = -1;  // counted again if a bookmark is set
                        }
                    } else {
                        std::wstring currentText = GetEditorRawText(source);
                        const uint64_t hash = HashText(currentText);
                        if (hash == edited.textHash) break;  // formatting only
                        edited.textHash = hash;
                        edited.textLength = static_cast<LONG>(currentText.size());
                        const int caretLine = 1 + static_cast<int>(std::count(currentText.begin(),
                            currentText.begin() + std::min<size_t>(static_cast<size_t>(std::max<LONG>(0, caret.cpMin)), currentText.size()), L'\r'));
                        const int lineCount = CountRealLines(currentText);
                        if (edited.logicalLineCount < 0) edited.logicalLineCount = lineCount;  // not counted: nothing to shift by
                        ShiftBookmarksForEdit(edited, lineCount, caretLine);
                        StoreEditorText(source, hash, std::move(currentText));
                    }
                    PreviewOnTextChanged(source);
                    const bool wasModified = g_app.documents[index].modified;
                    g_app.documents[index].modified = true;
                    MarkRecoveryDirty(static_cast<int>(index));
                    if (!wasModified) UpdateTabTitle(static_cast<int>(index));
                    UpdateStatusBar();
                    if (g_app.showLineNumbers && GutterWidthFor(source) != g_app.gutterWidth) LayoutChildren(window);
                    UpdateHorizontalScrollbar(source);
                    RefreshGutter();
                    TabDocument& changed = g_app.documents[index];
                    if (!IsEditorImeComposing(source)) {
                        ApplyBracketMatchHighlight(changed, true);  // re-applies the line highlight too
                    }
                    NormalizeBookmarks(changed);
                    changed.syntaxStale = true;  // tokens no longer match; the timer below re-tokenizes
                    if (EffectiveLanguage(changed) != kLanguagePlain || changed.syntaxHadColors ||
                        (changed.untitled && changed.language == kLanguageAuto)) {
                        SetTimer(window, kTimerHighlight, kHighlightDelayMs, nullptr);  // restarts on each keystroke
                    }
                    break;
                }
            }
            return 0;
        }
        if (notification == EN_VSCROLL) {
            for (TabDocument& document : g_app.documents) {
                if (document.editor == source) {
                    const int visibleLine = static_cast<int>(SendMessageW(
                        source, EM_GETFIRSTVISIBLELINE, 0, 0));
                    if (document.firstVisibleLine != visibleLine) {
                        document.firstVisibleLine = visibleLine;
                        g_app.stateDirty = true;
                    }
                    break;
                }
            }
            RefreshGutter();
            SyntaxOnViewChanged(source);
            UpdateStatusBar();
            return 0;
        }
        if (command == kIdLineSpacingSingle || command == kIdLineSpacing115 ||
            command == kIdLineSpacing150 || command == kIdLineSpacing200) {
            static constexpr int values[] = {100, 115, 150, 200};
            SetLineSpacingPercent(values[command - kIdLineSpacingFirst]);
            return 0;
        }
        if (command == kIdLineSpacingCustom) {
            OpenCustomLineSpacingDialog();
            return 0;
        }
        if (command == kIdTopSpacingCustom) {
            OpenCustomTopSpacingDialog();
            return 0;
        }
        if (command >= kIdEncodingFirst && command < kIdEncodingFirst + kEncodingCount) {
            SetActiveEncoding(command - kIdEncodingFirst);
            SetMenuState();
            return 0;
        }
        if (command >= kIdLineEndingFirst && command < kIdLineEndingFirst + kLineEndingCount) {
            SetActiveLineEnding(command - kIdLineEndingFirst);
            SetMenuState();
            return 0;
        }
        if (command >= kIdLanguageFirst && command < kIdLanguageFirst + kLanguageCount) {
            SetActiveLanguage(command - kIdLanguageFirst);
            SetMenuState();
            return 0;
        }

        if (command >= kIdSearchHistoryFirst && command < kIdSearchHistoryFirst + 20) {
            RunSearchFromHistory(command - kIdSearchHistoryFirst);
            return 0;
        }
        if (IsDataGeneratorCommand(command)) {
            OpenDataGeneratorDialog(command);
            return 0;
        }
        if (IsTextToolCommand(command)) {
            RunTextTool(command);
            SetMenuState();
            return 0;
        }
        if (command >= kIdThemeDark && command <= kIdThemeLast) {
            SetThemeKind(static_cast<ThemeKind>(command - kIdThemeDark));
            SetMenuState();
            return 0;
        }
        switch (command) {
        case kIdNewTabButton: NewDocument(); break;
        case kIdToolbarNew: NewDocument(); break;
        case kIdToolbarOpen: OpenFileDialog(); break;
        case kIdToolbarSave: SaveDocument(g_app.activeIndex, false); break;
        case kIdToolbarSaveAs: SaveDocument(g_app.activeIndex, true); break;
        case kIdFileSaveAll: SaveAllDocuments(); break;
        case kIdToolbarClose: CloseDocument(g_app.activeIndex); break;
        case kIdTabNext: SelectAdjacentTab(1); break;
        case kIdTabPrevious: SelectAdjacentTab(-1); break;
        case kIdTabTogglePinned:
            if (g_app.activeIndex >= 0 && g_app.activeIndex < static_cast<int>(g_app.documents.size())) {
                g_app.documents[static_cast<size_t>(g_app.activeIndex)].pinned =
                    !g_app.documents[static_cast<size_t>(g_app.activeIndex)].pinned;
                if (g_app.tabs) InvalidateRect(g_app.tabs, nullptr, FALSE);
                g_app.stateDirty = true;
            }
            break;
        case kIdToolbarUndo: HandleEditCommand(kIdEditUndo); break;
        case kIdToolbarRedo: HandleEditCommand(kIdEditRedo); break;
        case kIdToolbarFind: OpenFindDialog(false); break;
        case kIdFindNext: FindAgain(true); break;
        case kIdFindPrevious: FindAgain(false); break;
        case kIdToolbarReplace: OpenFindDialog(true); break;
        case kIdToolbarGoto: OpenGotoDialog(); break;
        case kIdToolbarFormat: FormatActiveDocument(); break;
        case kIdFileRename: RenameDocument(g_app.activeIndex); break;
        case kIdSearchInFolder: ShowSearchPanel(0, 0, -1, false); break;
        case kIdReplaceInFolder: ShowSearchPanel(0, 0, -1, true); break;
        case kIdSearchCurrentFile: ShowSearchPanel(2, 0, -1, false); break;
        case kIdSearchOpenFiles: ShowSearchPanel(1, 0, -1, false); break;
        case kIdSearchFileNames: ShowSearchPanel(0, 1, -1, false); break;
        case kIdSearchRegex: ShowSearchPanel(-1, 0, 1, false); break;
        case kIdToggleSearchPanel: ToggleSearchPanel(); break;
        case kIdExportSearchResults: ExportSearchResults(); break;
        case kIdCopySearchResults: CopyTextToClipboard(SearchResultsAsText()); ShowNotice(L"已复制全部搜索结果"); break;
        case kIdBookmarkSearchResult: BookmarkSelectedSearchResult(); break;
        case kIdClearSearchResults: ClearSearchResults(); break;
        case kIdSearchErrorLog: ShowSearchErrorLog(); break;
        case kIdUndoReplaceInFiles: UndoLastReplaceInFiles(); break;
        case kIdCompareFiles: CompareTwoFilesCommand(false); break;
        case kIdCompareStructure: CompareTwoFilesCommand(true); break;
        case kIdCompareWithFile: CompareActiveWithFileCommand(); break;
        case kIdCompareFolders: CompareFoldersCommand(); break;
        case kIdOpenLogViewer: OpenLogViewerCommand(); break;
        case kIdToggleToolbox: ToggleToolbox(!g_app.toolboxVisible); break;
        case kIdInsertSymbol: ShowSymbolTool(); break;
        case kIdToolbarRun: RunActiveDocument(); break;
        case kIdToolbarEncoding:
            ShowEncodingMenu(ToolbarItemScreenRect(kIdToolbarEncoding));
            break;
        case kIdToolbarLineNumbers:
            g_app.showLineNumbers = !g_app.showLineNumbers;
            g_app.stateDirty = true;
            LayoutChildren(window);
            break;
        case kIdToolbarWrap:
            g_app.wordWrap = !g_app.wordWrap;
            g_app.stateDirty = true;
            ApplyWordWrapAll();
            LayoutChildren(window);
            break;
        case kIdViewLivePreview: ToggleLivePreview(); break;
        case kIdViewZoomIn: ChangeEditorFontSize(1); break;
        case kIdViewZoomOut: ChangeEditorFontSize(-1); break;
        case kIdViewZoomReset: ChangeEditorFontSize(0); break;
        case kIdViewToggleBookmark:
            ToggleBookmarkAtCaret();
            break;
        case kIdViewNextBookmark:
            GotoBookmark(1);
            break;
        case kIdViewPreviousBookmark:
            GotoBookmark(-1);
            break;
        case kIdViewClearBookmarks:
            ClearBookmarks();
            break;
        case kIdViewWhitespace:
            g_app.showWhitespace = !g_app.showWhitespace;
            g_app.stateDirty = true;
            for (const TabDocument& document : g_app.documents) {
                if (IsScintillaEditor(document.editor)) ApplyScintillaStyles(document.editor);
                InvalidateRect(document.editor, nullptr, FALSE);
            }
            break;
        case kIdViewIndentGuides:
            g_app.showIndentGuides = !g_app.showIndentGuides;
            g_app.stateDirty = true;
            for (const TabDocument& document : g_app.documents) {
                if (IsScintillaEditor(document.editor)) ApplyScintillaStyles(document.editor);
                InvalidateRect(document.editor, nullptr, FALSE);
            }
            break;
        case kIdViewFoldCurrent:
            FoldCurrentBlock();
            break;
        case kIdViewUnfoldAll:
            UnfoldAllBlocks();
            break;
        case kIdToolbarTheme:
            ShowThemeMenu(ToolbarItemScreenRect(kIdToolbarTheme));
            break;
        case kIdToolbarSettings:
            OpenSettingsDialog();
            break;
        case kIdSettingsShortcuts:
            OpenShortcutDialog();
            break;
        case kIdPrefixSuffix:
            OpenPrefixSuffixDialog();
            break;
        case kIdBatchDelete:
            OpenBatchDeleteDialog();
            break;
        case kIdBatchSort: OpenBatchToolDialog(0); break;
        case kIdBatchDedupe: OpenBatchToolDialog(1); break;
        case kIdBatchInsert: OpenBatchToolDialog(2); break;
        case kIdBatchNumber: OpenBatchToolDialog(3); break;
        case kIdBatchRename: OpenBatchRenameDialog(); break;
        case kIdEditComplete:
            if (TabDocument* document = ActiveDocument()) ShowCompletion(document->editor, true);
            break;
        case kIdToggleCompletion:
            g_app.autoComplete = !g_app.autoComplete;
            g_app.stateDirty = true;
            ShowNotice(g_app.autoComplete ? L"已开启自动补全与代码片段" : L"已关闭自动补全与代码片段");
            break;
        case kIdEditSnippets: OpenSnippetFile(); break;
        case kIdSplitVertical: SplitToggle(1); break;
        case kIdSplitHorizontal: SplitToggle(2); break;
        case kIdSplitClose: SplitClose(); break;
        case kIdSplitWithNext:
            // The tab after the one already shown there, so repeating the command walks the tabs.
            if (g_app.documents.size() > 1 && g_app.activeIndex >= 0) {
                const int count = static_cast<int>(g_app.documents.size());
                int next = (g_split.other ? IndexOfEditor(g_split.other) : g_app.activeIndex) + 1;
                if (next >= count) next = 0;
                if (next == g_app.activeIndex) next = (next + 1) % count;
                SplitShowTab(next);
            }
            break;
        case kIdSplitFocusOther: SplitFocusOther(); break;
        case kIdFileOpenFolder: FileTreeChooseFolder(); break;
        case kIdViewFileTree: ShowFileTree(!g_app.fileTreeVisible); break;
        case kIdFileCloseFolder: FileTreeSetRoot(L""); break;
        case kIdMultiCaretNext:
            AddNextLineCaret();
            break;
        case kIdRectangleSelection:
            CreateRectangleCarets();
            break;
        case kIdClearMultiCaret:
            ClearMultiCarets();
            break;
        case kIdMacroToggle:
            ToggleMacroRecording();
            break;
        case kIdMacroPlay:
            PlayMacro();
            break;
        case kIdMacroClear:
            g_app.macroActions.clear();
            ShowNotice(L"最近宏已清除");
            break;
        case kIdFileNew: NewDocument(); break;
        case kIdFileOpen: OpenFileDialog(); break;
        case kIdFileSave: SaveDocument(g_app.activeIndex, false); break;
        case kIdFileSaveAs: SaveDocument(g_app.activeIndex, true); break;
        case kIdFileClose: CloseDocument(g_app.activeIndex); break;
        case kIdFileCloseAll: CloseAllDocuments(); break;
        case kIdFileReopenClosed: ReopenClosedDocument(); break;
        case kIdFileExit: HandleMainWindowClose(true); break;
        case kIdHelpRegex: ShowRegexHelp(window); break;
        case kIdHelpAbout: {
            const std::wstring about = L"MCnotepad " + VersionDescription() +
                L"\n轻量、快速、可恢复的 Windows 文本编辑器。\n\n版本类型：" + EditionDescription() +
                L"\n程序位置：" + CurrentExecutablePath() +
                L"\n数据位置：" + g_app.dataDirectory.wstring();
            MessageBoxW(window, about.c_str(), kWindowTitle, MB_ICONINFORMATION);
            break;
        }
        case kIdEditUndo:
        case kIdEditRedo:
        case kIdEditCut:
        case kIdEditCopy:
        case kIdEditPaste:
        case kIdEditSelectAll:
            HandleEditCommand(command);
            break;
        default:
            break;
        }
        SetMenuState();
        return 0;
    }
    case WM_DRAWITEM: {
        const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
        if (item != nullptr) {
            if (item->CtlType == ODT_COMBOBOX) DrawComboItem(*item);
        }
        return TRUE;
    }
    case WM_MEASUREITEM: {
        auto* measure = reinterpret_cast<MEASUREITEMSTRUCT*>(lParam);
        if (measure != nullptr && measure->CtlType == ODT_COMBOBOX) {
            measure->itemHeight = static_cast<UINT>(Scale(24));
            return TRUE;
        }
        return FALSE;
    }
    case WM_ERASEBKGND: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        RECT client{};
        GetClientRect(window, &client);
        FillRect(dc, &client, g_app.windowBrush);
        if (!IsRectEmpty(&g_app.editorInset)) FillRect(dc, &g_app.editorInset, g_app.editorBrush);
        return 1;
    }
    case WM_CTLCOLOREDIT: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, EditorForeground());
        SetBkColor(dc, EditorBackground());
        return reinterpret_cast<LRESULT>(g_app.editorBrush);
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSCROLLBAR: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        HWND control = reinterpret_cast<HWND>(lParam);
        const ThemePalette& palette = CurrentPalette();
        if (control == g_app.toolbar) {
            SetTextColor(dc, palette.toolbarText);
            SetBkColor(dc, palette.toolbarBackground);
            return reinterpret_cast<LRESULT>(g_app.toolbarBrush);
        }
        if (control == g_app.statusBar) {
            SetTextColor(dc, palette.statusText);
            SetBkColor(dc, palette.statusBackground);
            return reinterpret_cast<LRESULT>(g_app.statusBrush);
        }
        SetTextColor(dc, palette.controlText);
        SetBkColor(dc, palette.controlBackground);
        return reinterpret_cast<LRESULT>(g_app.controlBrush);
    }
    case WM_NOTIFY: {
        const NMHDR* header = reinterpret_cast<const NMHDR*>(lParam);
        if (header != nullptr && IsScintillaEditor(header->hwndFrom)) {
            const auto* notification = reinterpret_cast<const SCNotification*>(lParam);
            HWND editor = header->hwndFrom;
            SciEditor* state = SciFind(editor);
            switch (header->code) {
            case SCN_STYLENEEDED:
                SciStyleNeeded(editor, notification->position);
                return 0;
            case SCN_MODIFIED:
                if ((notification->modificationType & SC_MOD_INSERTTEXT) != 0 && notification->length > 0 &&
                    notification->length <= 4096 && state && state->pendingInserts.size() < 64) {
                    state->pendingInserts.emplace_back(notification->position, notification->length);
                }
                CompletionModified(editor, notification->modificationType, notification->position, notification->length);
                return 0;
            case SCN_CHARADDED:
                if (IsSplitMirror(editor)) SplitMirrorCharAdded(editor, notification->ch);
                CompletionCharAdded(editor, notification->ch);
                return 0;
            case SCN_AUTOCSELECTION:
                CompletionSelected(editor, notification->text, notification->position);
                return 0;
            case SCN_MARGINCLICK:
                if (IsSplitMirror(editor)) SplitMirrorMarginClick(editor, notification->position, notification->margin);
                SciMarginClick(editor, notification->position, notification->margin);
                return 0;
            case SCN_UPDATEUI:
                if ((notification->updated & SC_UPDATE_SELECTION) != 0) CompletionSelectionChanged(editor);
                // Loading can give an editor a new document object: the second view follows.
                if (g_split.mirror && editor == SplitActiveEditor() &&
                    Sci(g_split.mirror, SCI_GETDOCPOINTER) != Sci(editor, SCI_GETDOCPOINTER)) SplitSyncMirror();
                // RichEdit's EN_VSCROLL and EN_SELCHANGE, when the event mask asks for them.
                if (state && (notification->updated & SC_UPDATE_V_SCROLL) != 0 && (state->eventMask & ENM_SCROLL) != 0) {
                    SendMessageW(window, WM_COMMAND, MAKEWPARAM(0, EN_VSCROLL), reinterpret_cast<LPARAM>(editor));
                }
                if (state && (notification->updated & (SC_UPDATE_SELECTION | SC_UPDATE_CONTENT)) != 0 &&
                    (state->eventMask & ENM_SELCHANGE) != 0) {
                    SELCHANGE change{};
                    change.nmhdr = NMHDR{editor, 0, EN_SELCHANGE};
                    SciGetSelectionU16(editor, change.chrg.cpMin, change.chrg.cpMax);
                    SendMessageW(window, WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&change));
                }
                return 0;
            default:
                break;
            }
        }
        if (header != nullptr && header->code == EN_SELCHANGE) {
            UpdateStatusBar();
            ToolboxOnSelectionChanged();
            RefreshGutter();  // current-line number follows the caret
            if (TabDocument* document = ActiveDocument()) {
                // Formatting the document while the mouse is dragging a
                // selection resets RichEdit's active end and makes a
                // bottom-to-top selection jump.  Defer these visual updates
                // until WM_LBUTTONUP, after the selection is complete.
                if (!IsEditorSelectionDragActive(header->hwndFrom) &&
                    !IsEditorImeComposing(header->hwndFrom)) {
                    ApplyCurrentLineHighlight(*document);
                    ApplyBracketMatchHighlight(*document);
                }
            }
            return 0;
        }
        return 0;
    }
    case WM_CLOSE:
        HandleMainWindowClose();
        return 0;
    case WM_DROPFILES: {
        const HDROP drop = reinterpret_cast<HDROP>(wParam);
        if (drop == nullptr) return 0;
        const UINT count = DragQueryFileW(drop, 0xFFFFFFFFu, nullptr, 0);
        for (UINT index = 0; index < count; ++index) {
            const UINT length = DragQueryFileW(drop, index, nullptr, 0);
            if (length == 0) continue;
            std::vector<wchar_t> path(static_cast<size_t>(length) + 1, L'\0');
            if (DragQueryFileW(drop, index, path.data(), length + 1) != length) continue;
            g_app.pendingOpenFiles.emplace_back(path.data(), length);
        }
        DragFinish(drop);
        if (g_app.hiddenToTray || !IsWindowVisible(window)) RestoreMainWindowFromTray();
        else if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
        PostMessageW(window, kMessageOpenPendingFiles, 0, 0);
        return 0;
    }
    case WM_COPYDATA: {
        const auto* data = reinterpret_cast<const COPYDATASTRUCT*>(lParam);
        if (data == nullptr || data->dwData != kCopyDataOpenFiles) return FALSE;
        if (data->lpData != nullptr && data->cbData >= sizeof(wchar_t)) {
            const auto* chars = static_cast<const wchar_t*>(data->lpData);
            const size_t count = data->cbData / sizeof(wchar_t);
            size_t start = 0;
            for (size_t index = 0; index < count; ++index) {
                if (chars[index] != L'\0') continue;
                if (index > start) g_app.pendingOpenFiles.emplace_back(chars + start, index - start);
                start = index + 1;
            }
        }
        // Launching MCnotepad again (taskbar, Start menu, a double-clicked
        // file) must bring the window back, also when the X button only hid
        // it in the tray.
        if (g_app.hiddenToTray || !IsWindowVisible(window)) RestoreMainWindowFromTray();
        else if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
        // Open asynchronously: the sender is blocked until we return, and opening
        // can show message boxes.
        PostMessageW(window, kMessageOpenPendingFiles, 0, 0);
        return TRUE;
    }
    case WM_ACTIVATEAPP:
        if (!wParam) {
            // Save the real viewport before taskbar/tray deactivation.  The
            // editor can reflow while hidden, so relying only on tab switches
            // leaves the next restore parked on an old line (often line 11).
            for (TabDocument& document : g_app.documents) CaptureEditorState(document);
            g_app.stateDirty = true;
        } else {
            LayoutChildren(window);
            if (TabDocument* document = ActiveDocument()) {
                const LONG current = static_cast<LONG>(SendMessageW(
                    document->editor, EM_GETFIRSTVISIBLELINE, 0, 0));
                if (current != document->firstVisibleLine) {
                    SendMessageW(document->editor, EM_LINESCROLL, 0,
                        document->firstVisibleLine - current);
                }
            }
            RefreshGutter();
            PostMessageW(window, kMessageCheckExternalChanges, 0, 0);
        }
        return 0;
    case kMessageCheckExternalChanges:
        if (AppIsInModalState()) { g_deferredExternalCheck = true; return 0; }
        CheckExternalChanges();
        return 0;
    case WM_ENABLE:
        if (wParam) ResumeDeferredWork();
        return DefWindowProcW(window, message, wParam, lParam);
    case kMessageLoadDeferred:
        // The active tab was restored without its text; the window is shown now.
        if (TabDocument* document = ActiveDocument(); document && document->deferredLoad) {
            const int index = g_app.activeIndex;
            LoadDeferredDocument(*document);
            g_app.activeIndex = -1;  // reselect without capturing the loading caret
            SelectTab(index);
        }
        return 0;
    case kMessageOpenPendingFiles: {
        if (AppIsInModalState()) { g_deferredOpenFiles = true; return 0; }
        std::vector<std::wstring> files;
        files.swap(g_app.pendingOpenFiles);
        for (size_t f = 0; f < files.size(); ++f) {
            if (files[f] == L"--log" && f + 1 < files.size()) {
                OpenLogViewer(files[++f]);
                continue;
            }
            if ((files[f] == L"--diff" || files[f] == L"--diff-struct") && f + 2 < files.size()) {
                std::error_code error;
                if (fs::is_directory(files[f + 1], error) && fs::is_directory(files[f + 2], error)) CompareFolderPaths(files[f + 1], files[f + 2]);
                else CompareFiles(files[f + 1], files[f + 2], files[f] == L"--diff-struct");
                f += 2;
                continue;
            }
            OpenFileInNewTab(fs::path(files[f]));
        }
        SetMenuState();
        return 0;
    }
    case WM_DPICHANGED: {
        // Moved to a monitor with a different scale: rebuild fonts and sizes,
        // then take the size Windows suggests for the new DPI.
        g_app.dpi = HIWORD(wParam);
        CreateUiFonts();
        ApplyEditorFont();
        RefreshChrome();
        const auto* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(window, nullptr, suggested->left, suggested->top,
            suggested->right - suggested->left, suggested->bottom - suggested->top,
            SWP_NOZORDER | SWP_NOACTIVATE);
        LayoutChildren(window);
        InvalidateRect(window, nullptr, TRUE);
        return 0;
    }
    case WM_SYSCOMMAND:
        // No native menu bar: route Alt / Alt+letter / F10 to the custom one.
        if ((wParam & 0xFFF0) == SC_KEYMENU && HandleMenuKey(lParam)) return 0;
        return DefWindowProcW(window, message, wParam, lParam);
    case kMessageOpenMenuBar:
        OpenMenuBarItem(static_cast<int>(wParam));
        return 0;
    case WM_MENUSELECT:
        // Lets Right-arrow open a submenu instead of jumping to the next menu.
        g_menuSelectionHasPopup = (HIWORD(wParam) & MF_POPUP) != 0 && HIWORD(wParam) != 0xFFFF;
        return 0;
    case WM_QUERYENDSESSION:
        // Windows is shutting down / restarting / logging off. WM_CLOSE will not
        // arrive, so flush every snapshot now without blocking on prompts.
        PersistAll(true);
        return TRUE;
    case WM_ENDSESSION:
        if (wParam) {
            g_app.closing = true;
            KillTimer(window, kTimerAutosave);
            PersistAll(true);
            RemoveRunningMarker();
            // An installer or uninstaller (Restart Manager) is replacing the
            // program files: really exit, even when "close" means "hide to
            // tray". Unsaved tabs come back from their snapshots.
            if (lParam & ENDSESSION_CLOSEAPP) DestroyWindow(window);
        }
        return 0;
    case WM_DESTROY:
        RemovePropW(window, kDataKeyProperty);
        RemoveTrayIcon();
        DeleteObject(g_app.editorBrush);
        g_app.toolbarIconImages.clear();
        DeleteObject(g_app.toolbarBrush);
        DeleteObject(g_app.sidebarBrush);
        DeleteObject(g_app.windowBrush);
        DeleteObject(g_app.controlBrush);
        DeleteObject(g_app.statusBrush);
        if (g_app.gdiplusToken != 0) {
            GdiplusShutdown(g_app.gdiplusToken);
            g_app.gdiplusToken = 0;
        }
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, wParam, lParam);
    }
}

// Called when another MCnotepad already owns the session. Hands our command-line
// files (as absolute paths) to it and brings it to the front. This process must
// not touch session.dat / running.lock, otherwise the two instances would
// overwrite each other's session and report bogus crashes.
void ForwardToRunningInstance() {
    std::wstring payload;
    int argumentCount = 0;
    if (LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount)) {
        for (int index = 1; index < argumentCount; ++index) {
            const std::wstring argument = arguments[index];
            if (argument == L"--diff" || argument == L"--diff-struct" || argument == L"--log") {
                payload += argument;
                payload.push_back(L'\0');
                continue;
            }
            if (argument.empty() || argument[0] == L'-') continue;
            std::error_code error;
            const fs::path absolute = fs::absolute(fs::path(argument), error);
            payload += error ? argument : absolute.wstring();
            payload.push_back(L'\0');
        }
        LocalFree(arguments);
    }
    payload.push_back(L'\0');

    // The first instance may still be starting up; give it a few seconds.
    HWND target = nullptr;
    for (int attempt = 0; attempt < 50 && target == nullptr; ++attempt) {
        target = FindInstanceWindow();
        if (target == nullptr) Sleep(100);
    }
    if (target == nullptr) return;

    DWORD processId = 0;
    GetWindowThreadProcessId(target, &processId);
    AllowSetForegroundWindow(processId);
    COPYDATASTRUCT data{};
    data.dwData = kCopyDataOpenFiles;
    data.cbData = static_cast<DWORD>(payload.size() * sizeof(wchar_t));
    data.lpData = payload.data();
    DWORD_PTR result = 0;
    SendMessageTimeoutW(target, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&data),
        SMTO_ABORTIFHUNG, 5000, &result);
}

int RunSelfTests() {
    const auto expect = [](bool condition, std::source_location where = std::source_location::current()) {
        if (!condition) printf("self-test failed at line %u\n", static_cast<unsigned>(where.line()));
        return condition ? 0 : 1;
    };
    int failures = 0;
    failures += expect(FindMatchingBracket(L"{alpha [beta]}", 0) == 13);
    failures += expect(FindMatchingBracket(L"{alpha [beta]}", 12) == 7);
    failures += expect(HashText(L"abc") == HashText(L"abc"));
    failures += expect(HashText(L"abc") != HashText(L"abd"));
    failures += expect(DataUnescape(L"a\\nb\\t") == L"a\r\nb\t");
    BYTE modifiers = 0;
    WORD key = 0;
    failures += expect(ParseShortcutText(L"Ctrl+Shift+S", modifiers, key) &&
        (modifiers & FCONTROL) && (modifiers & FSHIFT) && key == 'S');
    failures += expect(ParseShortcutText(L"F5", modifiers, key) && modifiers == FVIRTKEY && key == VK_F5);
    failures += expect(ParseShortcutText(L"Ctrl+Down", modifiers, key) &&
        (modifiers & FCONTROL) && key == VK_DOWN);
    failures += expect(ParseShortcutText(L"", modifiers, key) && modifiers == 0 && key == 0);
    failures += expect(!ParseShortcutText(L"Ctrl+Unknown", modifiers, key));
    const auto lines = SplitLines(L"a\r\nb\nc");
    failures += expect(lines.size() == 3 && JoinLines(lines, L"\r") == L"a\rb\rc");
    const auto utf8Safe = [](const std::wstring& value) {
        return value.find(L'\uFFFD') == std::wstring::npos &&
            Utf8ToWide(WideToUtf8(value)) == value;
    };
    const auto containsCjk = [](const std::wstring& value) {
        return std::any_of(value.begin(), value.end(), [](wchar_t character) {
            return (character >= 0x3400 && character <= 0x4DBF) ||
                (character >= 0x4E00 && character <= 0x9FFF);
        });
    };
    // Exercise Chinese, punctuation, supplementary-plane characters and line breaks.
    const std::wstring unicodeSample = L"中文转换：你好，世界！\r\n第二行 \xD83D\xDE00";
    failures += expect(utf8Safe(unicodeSample));
    failures += expect(Utf8ToWide("\xE4\xB8\xAD\xE6\x96\x87\xE6\xB5\x8B\xE8\xAF\x95") == L"中文测试");
    for (int encoding = 0; encoding <= 3; ++encoding) {
        std::string bytes;
        std::wstring decoded;
        int detected = -1;
        failures += expect(EncodeTextBytes(unicodeSample, encoding, bytes));
        failures += expect(DecodeTextBytes(std::vector<char>(bytes.begin(), bytes.end()), &detected) == unicodeSample);
        failures += expect(detected == encoding);
    }
    const std::wstring encodedBase64 = Base64Encode(unicodeSample);
    std::wstring decodedBase64;
    failures += expect(Base64Decode(encodedBase64, decodedBase64) && decodedBase64 == unicodeSample);
    int decodedUrlParts = 0;
    failures += expect(UrlDecode(UrlEncode(unicodeSample), decodedUrlParts) == unicodeSample && decodedUrlParts > 0);

    std::wstring formattedJson;
    std::wstring formatError;
    failures += expect(FormatJson(L"{\"名称\":\"中文\",\"内容\":\"你好\"}", formattedJson, formatError) && utf8Safe(formattedJson));
    failures += expect(utf8Safe(FormatCss(L".标题 { content: \"中文\"; }")));
    failures += expect(utf8Safe(FormatJavaScript(L"const 文本 = \"中文\";")));
    failures += expect(utf8Safe(MinifyCss(L".标题 { content: \"中文\"; }")));
    failures += expect(utf8Safe(MinifyJavaScript(L"const 文本 = \"中文\";")));

    std::wstring converted;
    failures += expect(ConvertChineseScript(L"汉字转换：干燥", true, converted) &&
        converted.find(L"漢字") != std::wstring::npos && utf8Safe(converted));
    int pinyinCount = 0;
    std::wstring pinyinError;
    std::wstring pinyin;
    failures += expect(ConvertToPinyin(L"中文测试", PinyinMode::Plain, pinyin, pinyinCount, pinyinError) &&
        pinyinCount > 0 && utf8Safe(pinyin));
    std::wstring markdownResult;
    std::wstring markdownError;
    failures += expect(ShowdownConvert(L"# 中文标题\r\n\r\n你好，世界！", true, markdownResult, markdownError) &&
        utf8Safe(markdownResult));
    // Nested inline HTML (Showdown once relied on RegExp.$1, which Duktape
    // does not set), converted twice to cover the cached converter.
    for (int round = 0; round < 2; ++round) {
        std::wstring nested;
        failures += expect(ShowdownConvert(L"<span style=\"color:red\">**hi**</span> <font color=\"red\"><b>粗体</b></font> <span>`x`</span>", true, nested, markdownError) &&
            nested.find(L"<b>粗体</b></font>") != std::wstring::npos && nested.find(L"maximum nesting") == std::wstring::npos);
    }
    std::wstring htmlResult;
    failures += expect(ShowdownConvert(L"<h1>中文标题</h1><p>你好，世界！</p>", false, htmlResult, markdownError) &&
        utf8Safe(htmlResult));
    // Keep the developer conversion commands reachable from WM_COMMAND.
    // A regression here makes the menu appear clickable while doing nothing.
    failures += expect(IsTextToolCommand(kIdMarkdownToHtml) &&
        IsTextToolCommand(kIdHtmlToMarkdown));
    failures += expect(SniffLanguage(L"# 中文标题\r\n\r\n正文") == kLanguageMarkdown);

    for (int locale = 0; locale < 5; ++locale) {
        DataGeneratorOptions profile;
        profile.count = 2;
        profile.seed = 0xC0DE2026u + static_cast<uint64_t>(locale);
        profile.locale = locale;
        const std::wstring generated = GenerateDataText(kDataFullProfile, profile);
        failures += expect(!generated.empty() &&
            generated.find(L"姓名：") != std::wstring::npos &&
            generated.find(L"用户名：") != std::wstring::npos &&
            generated.find(L"电子邮箱：") != std::wstring::npos &&
            generated.find(L"个人简介：") != std::wstring::npos &&
            (locale != 0 || containsCjk(generated)) &&
            generated.find(L'\uFFFD') == std::wstring::npos && utf8Safe(generated));
        for (int command = kIdDataFirst; command <= kIdDataLast; ++command) {
            const std::wstring value = GenerateDataText(command, profile);
            failures += expect(value.find(L'\uFFFD') == std::wstring::npos &&
                value.find(L"[数据生成失败]") == std::wstring::npos && utf8Safe(value));
        }
    }
    // Batch identifier generation must advance one shared RNG/state.  A
    // regression here used to return ten identical UUIDs (and the same issue
    // affected several other identifier-like generators).
    {
        const int identifierCommands[] = {
            kDataUuid, kDataGuid, kDataUlid, kDataNanoId, kDataSnowflake,
            kDataOrderNumber, kDataSku, kDataBarcode, kDataSerialNumber,
            kDataRandomString, kDataPassword, kDataCaptcha, kDataApiKey,
            kDataToken, kDataJwt, kDataHex, kDataBase64, kDataHash
        };
        for (const int command : identifierCommands) {
            DataGeneratorOptions options;
            options.count = 20;
            options.length = 16;
            options.seed = 0x51A7E2026u + static_cast<uint64_t>(command);
            const std::vector<std::wstring> values = SplitLines(GenerateDataText(command, options));
            std::unordered_set<std::wstring> distinct(values.begin(), values.end());
            failures += expect(values.size() == 20 && distinct.size() == values.size());
        }
    }
    // UTF-16 without a BOM is recognised instead of being cut at the first NUL.
    {
        const std::string le("H\0i\0 \0\x2D\x4E", 8);  // "Hi " + U+4E2D, UTF-16 LE
        std::vector<char> bytes(le.begin(), le.end());
        int encoding = -1;
        const std::wstring text = DecodeTextBytes(bytes, &encoding);
        failures += expect(encoding == 2 && text == L"Hi \u4E2D");
        std::vector<char> big{'\0', 'O', '\0', 'K'};
        failures += expect(DecodeTextBytes(big, &encoding) == L"OK" && encoding == 3);
        std::vector<char> ascii{'a', 'b', 'c', 'd'};
        failures += expect(GuessBomlessUtf16(ascii) == 0);
        failures += expect(HasNulCharacter(std::wstring(L"a\0b", 3)) && !HasNulCharacter(L"ab"));
    }
    // Replace in files only rewrites files whose bytes survive a round trip.
    {
        const std::string clean = "\xE4\xB8\xAD\xE6\x96\x87 ok";  // UTF-8 "中文 ok"
        const std::string damaged = clean + "\xFF";
        for (const std::string& sample : {clean, damaged}) {
            std::vector<char> bytes(sample.begin(), sample.end());
            int encoding = 0;
            std::string again;
            EncodeTextBytes(DecodeTextBytes(bytes, &encoding), encoding, again);
            failures += expect((again == sample) == (sample == clean));
        }
    }
    // Bookmarks move with inserted/removed lines.
    {
        TabDocument document;
        document.logicalLineCount = 10;
        document.bookmarks = {2, 5, 9};
        ShiftBookmarksForEdit(document, 12, 4);   // 2 lines inserted ending at line 4 (edit at line 2)
        failures += expect((document.bookmarks == std::vector<int>{2, 7, 11}));
        ShiftBookmarksForEdit(document, 9, 3);    // lines 4..6 removed, caret on line 3
        failures += expect((document.bookmarks == std::vector<int>{2, 4, 8}));
    }
    // Regex suffix: the trailing match, not the first one.
    {
        PrefixSuffixMatch match;
        std::wstring error;
        failures += expect(PrefixSuffixRegexSearch(L"a1b2", LR"(\d+)", true, false, match, error) && match.found && match.start == 3 && match.length == 1);
        PrefixSuffixMatch none;
        failures += expect(PrefixSuffixRegexSearch(L"a1b", LR"(\d+)", true, false, none, error) && !none.found);
    }
    // Wrap by width: breaks at spaces, keeps surrogate pairs whole.
    {
        std::vector<std::wstring> out;
        int breaks = 0;
        WrapLineByWidth(L"aaa bbb ccc", 5, out, breaks);
        failures += expect((out == std::vector<std::wstring>{L"aaa", L"bbb", L"ccc"}) && breaks == 2);
        out.clear();
        WrapLineByWidth(L"ab\U0001F600cd", 3, out, breaks);  // emoji = 2 UTF-16 units at positions 2-3
        failures += expect(out.size() >= 2 && out[0] == L"ab" && out[1].substr(0, 2) == L"\U0001F600");
    }
    // Hit line ends come from the line table.
    {
        std::vector<SearchHit> hits;
        DescribeHits(L"one\ntwo x\nthree", {{8, 1}}, hits);
        failures += expect(hits.size() == 1 && hits[0].line == 2 && hits[0].column == 5 && hits[0].lineText == L"two x");
    }
    // YAML block text is one value: a change inside it is reported.
    {
        YamlDoc left, right;
        std::wstring error;
        left.Parse({L"job:", L"  script: |", L"    echo a: 1", L"    done", L"  name: x"}, error);
        right.Parse({L"job:", L"  script: |", L"    echo b: 1", L"    done", L"  name: x"}, error);
        const auto rows = CompareStructItems(left.Items(), right.Items());
        failures += expect(rows.size() == 1 && rows[0].path == L"job.script" && rows[0].kind == RowKind::Changed);
        failures += expect(left.Take(L"job.script", right, error));
        failures += expect(CompareStructItems(left.Items(), right.Items()).empty());
    }
    // Folder compare matches names case-insensitively.
    {
        wchar_t tempRoot[MAX_PATH]{};
        GetTempPathW(MAX_PATH, tempRoot);
        const fs::path folder = fs::path(tempRoot) / (L"mcnotepad-folders-" + std::to_wstring(GetCurrentProcessId()));
        std::error_code error;
        fs::create_directories(folder, error);
        WriteBinaryFile(folder / L"README.md", "x");
        std::unordered_map<std::wstring, FolderFileInfo> files;
        ListFolderFiles(folder.wstring(), files);
        failures += expect(files.count(L"readme.md") == 1 && files[L"readme.md"].relative == L"README.md");
        fs::remove_all(folder, error);
    }
    // Selection direction survives capture/restore.
    {
        LoadLibraryW(L"Msftedit.dll");
        HWND edit = CreateWindowExW(0, L"RICHEDIT50W", L"line one\rline two\rline three", WS_POPUP | ES_MULTILINE, 0, 0, 200, 100, nullptr, nullptr, nullptr, nullptr);
        if (edit) {
            SendMessageW(edit, EM_SETSEL, 15, 3);  // made upwards: caret at 3
            const SelectionState saved = CaptureSelection(edit);
            failures += expect(saved.caretAtStart && saved.range.cpMin == 3 && saved.range.cpMax == 15);
            CHARRANGE flat{3, 15};
            SendMessageW(edit, EM_SETSEL, 0, 0);
            RestoreSelection(edit, saved);
            const SelectionState after = CaptureSelection(edit);
            failures += expect(after.caretAtStart && after.range.cpMin == 3 && after.range.cpMax == 15);
            (void)flat;
            DestroyWindow(edit);
        }
    }
    // Toolbox tools (14a_toolbox_tools.cpp).
    {
        failures += expect(ApplyNamingStyle(SplitIdentifierWords(L"HTTPServerError_code"), kNameCamel) == L"httpServerErrorCode" &&
            ApplyNamingStyle(SplitIdentifierWords(L"orderItemId"), kNameConstant) == L"ORDER_ITEM_ID");
        std::wstring out, status;
        RunRadixTool(L"0xFF & 0x0F", 0, out, status);
        failures += expect(out.find(L"0xF\r\n") != std::wstring::npos);
        out.clear();
        RunRadixTool(L"123456789012345678901234567890", 0, out, status);
        failures += expect(out.find(L"0x18EE90FF6C373E0EE4E3F0AD2") != std::wstring::npos);
        out.clear();
        RunColorTool(L"rgba(255, 0, 0, 0.5)", out, status);
        failures += expect(out.find(L"#FF000080") != std::wstring::npos && g_toolColor == static_cast<int>(RGB(255, 0, 0)));
        failures += expect(FormatSql(L"select a,b -- c\nfrom t where x=-1 and count(*)>1", false) == L"SELECT a, b FROM t WHERE x = -1 AND COUNT(*) > 1");
        bool html = false;
        failures += expect(FormatMarkup(L"<a><b>x</b><c/></a>", true, html) == L"<a>\r\n  <b>x</b>\r\n  <c/>\r\n</a>" && !html);
        // JSON -> YAML -> JSON keeps the data (types, nesting, awkward strings).
        const std::wstring json = L"{\"s\":\"y: z\",\"v\":\"1.0\",\"n\":8,\"b\":true,\"z\":null,\"list\":[{\"k\":1},{\"k\":2}],\"e\":[]}";
        std::wstring yaml, back, again;
        RunConvertTool(json, kConvJsonYaml, yaml, status);
        RunConvertTool(yaml, kConvYamlJson, back, status);
        RunConvertTool(json, kConvYamlJson, again, status);  // JSON is flow YAML
        DataValue original;
        JsonReader(json).Read(original, status);
        std::wstring expected;
        WriteJson(original, 0, expected);
        failures += expect(back == expected);
        std::wstring csv;
        RunConvertTool(L"id,code\r\n1,007", kConvCsvJson, csv, status);
        failures += expect(csv.find(L"\"code\": \"007\"") != std::wstring::npos && csv.find(L"\"id\": 1") != std::wstring::npos);
        std::wstring types;
        RunCodeGenTool(L"{\"items\":[{\"qty\":1},{\"sku\":\"A\"}]}", kCodeTypeScript, types, status);
        failures += expect(types.find(L"items: Item[];") != std::wstring::npos && types.find(L"qty?: number;") != std::wstring::npos);
    }
    // File tree paths and split panes (09b_file_tree.cpp, 04b_split_view.cpp).
    {
        const std::wstring savedRoot = g_app.fileTreeRoot;
        g_app.fileTreeRoot = L"D:\\work\\proj";
        std::wstring relative;
        failures += expect(FileTreeUnderRoot(L"d:\\WORK\\proj\\src\\a.txt", relative) && relative == L"src\\a.txt");
        failures += expect(FileTreeUnderRoot(L"D:\\work\\proj", relative) && relative.empty());
        failures += expect(!FileTreeUnderRoot(L"D:\\work\\project\\a.txt", relative) && !FileTreeUnderRoot(L"D:\\work", relative));
        g_app.fileTreeRoot = L"D:\\";
        failures += expect(FileTreeUnderRoot(L"D:\\a\\b.txt", relative) && relative == L"a\\b.txt");
        g_app.fileTreeRoot = savedRoot;
        failures += expect(FileTreeValidName(L"a.txt") && !FileTreeValidName(L"a:b") && !FileTreeValidName(L"..") && !FileTreeValidName(L"end."));
        // Without a split the editor keeps the whole area.
        const RECT area{10, 20, 810, 620};
        const RECT whole = SplitLayout(area);
        failures += expect(EqualRect(&whole, &area) && !SplitActive());
    }
    // Lookbehind in user regexes (03a_user_regex.cpp).
    {
        const auto all = [](const UserRegex& regex, const std::wstring& text) {
            std::wstring out;
            regex.ForEach(text, [&](const std::wsmatch& match, size_t) { out += match.str(0) + L"|"; return true; });
            return out;
        };
        const auto flags = std::regex_constants::ECMAScript;
        const std::wstring url = L"https://x.com/dp/B0ABC/ref=1 https://x.com/gp/B0XYZ/ https://x.com/dp/B0DEF?k=1";
        failures += expect(all(UserRegex(L"(?<=dp/)[^/?]+", flags), url) == L"B0ABC|B0DEF|");
        failures += expect(all(UserRegex(L"(?<!dp/)B0[A-Z]+", flags), url) == L"B0XYZ|");
        failures += expect(all(UserRegex(L"(?<=\\$)\\d+(?=元)", flags), L"$12元 13元 $14") == L"12|");
        failures += expect(all(UserRegex(L"(?<=a)(?<!ba)x", flags), L"ax bax cx ax") == L"x|x|");
        failures += expect(all(UserRegex(L"(?<=^|,)[^,\n]*", flags | std::regex_constants::multiline), L"a,bb,\nc") == L"a|bb||c|");
        failures += expect(UserRegex(L"(?<=dp/)([A-Z0-9]+)", flags).Replace(L"dp/AB1 xp/CD2 dp/EF3", L"[$1]") == L"dp/[AB1] xp/CD2 dp/[EF3]");
        failures += expect(all(UserRegex(L"(?<=dp/)[^/]+", flags | std::regex_constants::icase), L"DP/abc") == L"abc|");
        // Matches far from the start look back only a short stretch, not the whole text.
        failures += expect(all(UserRegex(L"(?<=k=)\\d", flags), std::wstring(5000, L'.') + L"k=7") == L"7|");
        const auto rejects = [](const wchar_t* pattern, const wchar_t* needle) {
            try { UserRegex(pattern, std::regex_constants::ECMAScript); }
            catch (const std::regex_error& error) { return RegexErrorText(error).find(needle) != std::wstring::npos; }
            return false;
        };
        failures += expect(rejects(L"a(?<=b)c", L"最前面") && rejects(L"(?<name>a)", L"命名分组") && rejects(L"(?i)abc", L"内联"));
        failures += expect(rejects(L"(?<=a)b|c", L"括号") && rejects(L"(abc", L"圆括号") && rejects(L"*a", L"重复"));
        // Prefix / suffix tool: the suffix keeps its end anchor behind the lookbehind.
        PrefixSuffixMatch found;
        std::wstring error;
        failures += expect(PrefixSuffixRegexSearch(L"name_v12", L"(?<=_v)\\d+", true, false, found, error) && found.found && found.start == 6 && found.length == 2);
    }
    // Built-in regex presets: each compiles and finds its example.
    {
        const wchar_t* samples[] = {
            L"见 https://a.com/x?y=1 。", L"mail me@a-b.cn now", L"电话13812345678号", L"ip 192.168.1.20 ok",
            L"于2024/1/5签", L"共 -3.5 元", L"abc汉字def", L"https://x.com/dp/B0ABCDEFGH/ref", L"/p?a=1&id=77&b",
            L"say \"hi\" ok", L"[tag] x", L"<b>x</b>", L"line  \nnext",
        };
        const wchar_t* expected[] = {
            L"https://a.com/x?y=1", L"me@a-b.cn", L"13812345678", L"192.168.1.20", L"2024/1/5", L"-3.5", L"汉字",
            L"B0ABCDEFGH", L"77", L"\"hi\"", L"[tag]", L"<b>", L"  ",
        };
        failures += expect(std::size(kRegexPresets) == std::size(samples) && std::size(samples) == std::size(expected));
        for (size_t i = 0; i < std::size(kRegexPresets) && i < std::size(samples); ++i) {
            bool ok = false;
            try {
                const UserRegex regex(kRegexPresets[i].pattern, std::regex_constants::ECMAScript | std::regex_constants::multiline);
                std::wsmatch match;
                const std::wstring sample = samples[i];
                ok = regex.Search(sample, match) && match.str(0) == expected[i];
            } catch (const std::exception&) {}
            failures += expect(ok);
        }
    }
    // Extracting the characters next to a marker (11_preview_extract.cpp).
    {
        const auto joined = [](const std::vector<std::wstring>& parts) {
            std::wstring out;
            for (const std::wstring& part : parts) out += part + L"|";
            return out;
        };
        const std::wstring url = L"https://www.amazon.com/dp/B0027MF964";
        failures += expect(joined(ExtractNextToMarker(url, L"/dp/", false, 1, 10, false, true)) == L"B0027MF964|");
        failures += expect(joined(ExtractNextToMarker(url, L"/dp/", false, 1, 5, false, true)) == L"B0027|");
        failures += expect(joined(ExtractNextToMarker(url, L"/dp/", false, 3, 6, false, true)) == L"027M|");
        failures += expect(joined(ExtractNextToMarker(url, L"/DP/", false, 0, 0, false, true)) == L"B0027MF964|");
        failures += expect(ExtractNextToMarker(url, L"/DP/", false, 0, 0, true, true).empty());
        failures += expect(joined(ExtractNextToMarker(url, L"/dp/", false, 8, 0, false, true)) == L"964|");
        failures += expect(joined(ExtractNextToMarker(url, L"/dp/", false, 0, 20, false, true)) == L"B0027MF964|");
        failures += expect(ExtractNextToMarker(url, L"/dp/", false, 11, 12, false, true).empty());
        const std::wstring query = L"x.com/dp/B0ABC/ref=1?k=a /dp/B0XYZ";
        failures += expect(joined(ExtractNextToMarker(query, L"/dp/", false, 0, 0, false, true)) == L"B0ABC|B0XYZ|");
        failures += expect(joined(ExtractNextToMarker(query, L"/dp/", false, 0, 0, false, false)) == L"B0ABC/ref=1?k=a |B0XYZ|");
        // Before: counted leftwards from the marker, original order kept.
        failures += expect(joined(ExtractNextToMarker(L"img/photo2024.jpg", L".jpg", true, 0, 0, false, true)) == L"photo2024|");
        failures += expect(joined(ExtractNextToMarker(L"img/photo2024.jpg", L".jpg", true, 1, 4, false, true)) == L"2024|");
        failures += expect(joined(ExtractNextToMarker(L"img/photo2024.jpg", L".jpg", true, 5, 0, false, true)) == L"photo|");
        failures += expect(joined(ExtractNextToMarker(L"img/photo2024.jpg", L".jpg", true, 0, 0, false, false)) == L"img/photo2024|");
        failures += expect(joined(ExtractNextToMarker(L"a元 b12元", L"元", true, 0, 0, false, true)) == L"a|b12|");
    }
    // Autocomplete and snippets (04a_completion.cpp).
    {
        const std::vector<Snippet> parsed = ParseSnippets(L"# comment\n=== for | js, py | 循环\nfor (${1:i}; ${1:i} < $2;) {\n\t$0\n}\n\n=== sig | * | \n-- $$1 ${1:me}\n=== empty | js |\n");
        failures += expect(parsed.size() == 2 && parsed[0].trigger == L"for" && parsed[0].languages.size() == 2 && parsed[0].description == L"循环");
        failures += expect(parsed[0].body == L"for (${1:i}; ${1:i} < $2;) {\n\t$0\n}" && parsed[1].languages.empty());
        failures += expect(FindSnippet(parsed, kLanguageTypeScript, L"for") == &parsed[0] && FindSnippet(parsed, kLanguageGo, L"for") == nullptr);
        failures += expect(FindSnippet(parsed, kLanguageGo, L"sig") == &parsed[1]);
        std::vector<SnippetStop> stops;
        const std::string text = ExpandSnippetBody(parsed[0].body, "  ", stops);
        failures += expect(text == "for (i; i < ;) {\r  \t\r  }" && stops.size() == 4);
        failures += expect(stops[0].index == 1 && stops[0].start == 5 && stops[0].end == 6 && stops[2].index == 2 && stops[2].start == 12 && stops[2].end == 12);
        failures += expect(stops[3].index == 0 && stops[3].start == 20);
        failures += expect(ExpandSnippetBody(parsed[1].body, "", stops) == "-- $1 me" && stops.size() == 2 && stops[1].index == 0 && stops[1].start == 8);
        failures += expect(!ParseSnippets(kBuiltinSnippets).empty() && FindSnippet(ParseSnippets(kBuiltinSnippets), kLanguagePython, L"def") != nullptr);

        // Placeholder ranges follow typing: "ab" typed over the selected first stop.
        SnippetSession session;
        session.begin = 0; session.end = 22;
        ExpandSnippetBody(parsed[0].body, "", session.stops);
        session.order = {1, 2, 0};
        SnippetTrackChange(session, false, 5, 1);
        SnippetTrackChange(session, true, 5, 1);
        SnippetTrackChange(session, true, 6, 1);
        failures += expect(session.stops[0].start == 5 && session.stops[0].end == 7 && session.stops[1].start == 9 && session.stops[1].end == 10);
        failures += expect(session.stops[2].start == 13 && session.end == 23);

        const std::string document = "let counter = 1; const config = {}; count; con; 123abc; contact";
        std::set<std::string> words;
        CollectDocumentWords(document.data(), document.size(), "co", 43, words);
        failures += expect(words == std::set<std::string>{"config", "const", "contact", "count", "counter"});
        const std::vector<std::string> candidates = CompletionCandidates(kLanguageJavaScript, "fo", document.data(), document.size(), 9999, parsed);
        failures += expect(!candidates.empty() && candidates[0].rfind("for  ", 0) == 0 && std::find(candidates.begin(), candidates.end(), "for") != candidates.end());
        const std::vector<std::string> sql = CompletionCandidates(kLanguageSql, "SEL", nullptr, 0, 0, {});
        failures += expect(std::find(sql.begin(), sql.end(), "SELECT") != sql.end());
        failures += expect(ThemeSyntaxColors(ThemeKind::Violet) != nullptr && ThemeSyntaxColors(ThemeKind::Dark) == nullptr);
    }
    // Batch tools: sort, dedupe, insert, numbering, file rename (09a_batch_tools.cpp).
    {
        const auto run = [](int tool, const std::wstring& text, BatchValues v) {
            std::wstring summary, error;
            const std::wstring out = BatchToolSpecs()[static_cast<size_t>(tool)].transform(text, v, summary, error);
            return error.empty() ? out : L"!" + error;
        };
        BatchValues v;
        v.mode = kSortNatural;
        failures += expect(run(0, L"item10\ritem2\ritem1", v) == L"item1\ritem2\ritem10");
        v.mode = kSortNumber; v.x = true;
        failures += expect(run(0, L"a 3\rb\rc 12.5\rd -1", v) == L"c 12.5\ra 3\rd -1\rb");
        v = {}; v.mode = kSortColumn; v.a = L"2";
        failures += expect(run(0, L"x,30\ry,4\rz,100", v) == L"y,4\rx,30\rz,100");
        v = {}; v.mode = kSortLength; v.z = true;
        failures += expect(run(0, L"ccc\r\ra\rbb", v) == L"a\rbb\rccc");
        v = {}; v.mode = kSortReverse;
        failures += expect(run(0, L"1\r2\r3", v) == L"3\r2\r1");
        v = {}; v.mode = kSortText; v.y = true;
        failures += expect(run(0, L"b\rA\rc", v) == L"A\rb\rc");

        const std::wstring dup = L"a\rB\rb\r\ra\rc\r";
        v = {}; v.mode = kDedupeKeepFirst; v.x = true; v.z = true;
        failures += expect(run(1, dup, v) == L"a\rB\r\rc\r");
        v.mode = kDedupeKeepLast;
        failures += expect(run(1, dup, v) == L"b\r\ra\rc\r");
        v.mode = kDedupeOnlyRepeated;
        failures += expect(run(1, dup, v) == L"a\rB\r\r");
        v.mode = kDedupeOnlyUnique;
        failures += expect(run(1, dup, v) == L"\rc\r");
        v.mode = kDedupeCount;
        failures += expect(run(1, L"x\ry\rx\rx\ry\rz", v) == L"3\tx\r2\ty\r1\tz");

        v = {}; v.mode = kInsertAfterLine; v.a = L"2"; v.b = L"--";
        failures += expect(run(2, L"1\r2\r3", v) == L"1\r2\r--\r3");
        v.mode = kInsertEveryN; v.a = L"2"; v.b = L"# {n}"; v.c = L"1";
        failures += expect(run(2, L"1\r2\r3\r4\r5", v) == L"1\r2\r# 1\r3\r4\r# 2\r5");
        v.mode = kInsertAtColumn; v.a = L"1"; v.b = L"-"; v.x = true;
        failures += expect(run(2, L"ab\r\rcd", v) == L"a-b\r\rc-d");
        v = {}; v.mode = kInsertTop; v.b = L"head\\nline";
        failures += expect(run(2, L"x", v) == L"head\rline\rx");
        v.mode = kInsertBeforeLine; v.a = L"9";
        failures += expect(run(2, L"x", v)[0] == L'!');

        v = {}; v.mode = kNumberAdd; v.a = L"{n:2}. "; v.b = L"1"; v.c = L"1"; v.x = true;
        failures += expect(run(3, L"a\r\r  b", v) == L"01. a\r\r  02. b");
        v.a = L"第{cn}条 "; v.b = L"9";
        failures += expect(run(3, L"a\rb\rc", v) == L"第九条 a\r第十条 b\r第十一条 c");
        v.mode = kNumberRenumber; v.a = L"{n}. "; v.b = L"1";
        failures += expect(run(3, L"3. a\r7) b\r（2）c\r①d", v) == L"1. a\r2. b\r3. c\r4. d");
        v.mode = kNumberRemove;
        failures += expect(run(3, L"1. a\r2、b\r第3条 c\rIV. d\rplain", v) == L"a\rb\rc\rd\rplain");
        failures += expect(FillNumberTemplate(L"{a}{A}{i}{I}{circle}", 28) == L"abABxxviiiXXVIII(28)" && FillNumberTemplate(L"{circle}{I}", 4) == L"④IV");
        failures += expect(ChineseCount(105) == L"一百零五" && ChineseCount(2010) == L"二千零一十" && ChineseCount(15) == L"十五");

        // Renaming: swapping two names, conflicts, bad characters, undo.
        const fs::path folder = fs::temp_directory_path() / (L"mcren_selftest_" + std::to_wstring(GetCurrentProcessId()));
        fs::remove_all(folder);
        fs::create_directories(folder);
        for (const wchar_t* name : {L"a.txt", L"b.txt", L"keep.md"}) std::ofstream(folder / name) << "x";
        std::vector<RenameItem> items;
        for (const wchar_t* name : {L"a.txt", L"b.txt"}) { RenameItem item; item.folder = folder.wstring(); item.name = name; items.push_back(item); }
        RenameRule rule;
        rule.mode = kRenTemplate; rule.a = L"photo_{n:3}"; rule.c = L"1";
        std::wstring error;
        failures += expect(ComputeRenameTargets(items, rule, error) == 2 && items[0].target == L"photo_001.txt" && items[1].target == L"photo_002.txt");
        rule = {}; rule.mode = kRenTemplate; rule.a = L"keep"; rule.withExtension = false;
        ComputeRenameTargets(items, rule, error);
        failures += expect(items[0].status == L"重名冲突");
        rule = {}; rule.mode = kRenAffix; rule.a = L"x:";
        ComputeRenameTargets(items, rule, error);
        failures += expect(items[0].status.find(L"非法") != std::wstring::npos);
        rule = {}; rule.mode = kRenExtension; rule.a = L".md";
        items.push_back({folder.wstring(), L"keep.md"});
        failures += expect(ComputeRenameTargets(items, rule, error) == 2 && items[2].status == L"不变");
        rule = {}; rule.mode = kRenReplace; rule.a = L"([ab])"; rule.b = L"$1$1"; rule.regex = true;
        failures += expect(ComputeRenameTargets(items, rule, error) == 2 && items[0].target == L"aa.txt");
        // a <-> b swap goes through temporary names.
        const std::vector<RenameUndo> swap = {{(folder / L"a.txt").wstring(), (folder / L"b.txt").wstring()}, {(folder / L"b.txt").wstring(), (folder / L"a.txt").wstring()}};
        std::ofstream(folder / L"a.txt") << "A";
        failures += expect(RenamePairs(swap).empty());
        { std::ifstream in(folder / L"b.txt"); std::string content; in >> content; failures += expect(content == "A"); }
        failures += expect(!RenamePairs({{(folder / L"missing.txt").wstring(), (folder / L"z.txt").wstring()}}).empty() && fs::exists(folder / L"a.txt"));
        fs::remove_all(folder);
    }
    // Batch deletion (09_dialogs_rename_prefix.cpp).
    {
        const std::wstring ten = L"1\r2\r3\r4\r5\r6\r7\r8\r9\r10";
        const auto run = [&](int mode, int n, int m, const std::wstring& keyword = L"", bool inclusive = false) {
            BatchDeleteRule rule;
            rule.mode = mode; rule.n = n; rule.m = m; rule.keyword = keyword; rule.inclusive = inclusive;
            std::wstring error;
            return TransformBatchDelete(ten, rule, error).text;
        };
        failures += expect(run(kBdBefore, 4, 0) == L"4\r5\r6\r7\r8\r9\r10" && run(kBdBefore, 4, 0, L"", true) == L"5\r6\r7\r8\r9\r10");
        failures += expect(run(kBdAfter, 3, 0) == L"1\r2\r3" && run(kBdRange, 2, 9) == L"1\r10");
        failures += expect(run(kBdList, 0, 0, L"1，3、5-8,10-") == L"2\r4\r9" && run(kBdFirst, 3, 0) == L"4\r5\r6\r7\r8\r9\r10");
        failures += expect(run(kBdLast, 8, 0) == L"1\r2" && run(kBdEveryNth, 3, 3) == L"1\r2\r4\r5\r7\r8\r10");
        failures += expect(run(kBdOdd, 0, 0) == L"2\r4\r6\r8\r10" && run(kBdContains, 0, 0, L"1") == L"2\r3\r4\r5\r6\r7\r8\r9");
        BatchDeleteRule rule;
        rule.mode = kBdBeforeText; rule.keyword = L"=";
        std::wstring error;
        failures += expect(TransformBatchDelete(L"a = 1\rb=2\rc", rule, error).text == L"= 1\r=2\rc");
        rule.inclusive = true; rule.mode = kBdAfterText;
        failures += expect(TransformBatchDelete(L"a = 1\rb=2\rc", rule, error).text == L"a \rb\rc");
        rule.mode = kBdCharsKeep; rule.n = 2;
        failures += expect(TransformBatchDelete(L"abcd\r中文测试\rx", rule, error).text == L"ab\r中文\rx");
        rule.mode = kBdDuplicate;
        failures += expect(TransformBatchDelete(L"a\rb\ra\rb\rc", rule, error).text == L"a\rb\rc");
    }
    // Second batch of toolbox tools: checked against published values.
    {
        std::wstring out, status;
        RunHmacTool(L"The quick brown fox jumps over the lazy dog", kHmacSha256, L"key", out, status);
        failures += expect(out.find(L"f7bc83f430538424b13298e6aa6fb143ef4d59a14946175997479dbc2d1a3cd8") != std::wstring::npos);
        failures += expect(Crc32("123456789") == 0xCBF43926u);
        failures += expect(Base32Encode("foobar") == L"MZXW6YTBOI======" && Base58Encode("hello world") == L"StV1DL6CwTryKyV");
        std::string bytes;
        failures += expect(Base58Decode(L"StV1DL6CwTryKyV", bytes) && bytes == "hello world" && Base32Decode(L"MZXW6YTBOI======", bytes) && bytes == "foobar");
        out.clear();
        RunCryptoTool(L"hello \u4e16\u754c", kCryptoAesEncrypt, L"1234567890abcdef", L"abcdef9876543210", out, status);  // same as .NET Aes CBC
        failures += expect(out.find(L"U9KW9wC7up5NJ7vzekNoGg==") != std::wstring::npos);
        out.clear();
        RunCryptoTool(L"25b13282b86cce73dfc837721e242291", kCryptoAesDecrypt, L"hex:31323334353637383930616263646566", L"", out, status);
        failures += expect(out == L"hello \u4e16\u754c");
        out.clear();
        RunAmountTool(L"1010.05", out, status);
        failures += expect(out.find(L"\u58f9\u4edf\u96f6\u58f9\u62fe\u5143\u96f6\u4f0d\u5206") != std::wstring::npos);  // 壹仟零壹拾元零伍分
        out.clear();
        RunAmountTool(L"100000001", out, status);
        failures += expect(out.find(L"\u58f9\u4ebf\u96f6\u58f9\u5143\u6574") != std::wstring::npos);  // 壹亿零壹元整
        out.clear();
        RunCronTool(L"0 9 * * 1-5", out, status);
        failures += expect(out.find(L"09:00:00") != std::wstring::npos && out.find(L"\u661f\u671f\u516d") == std::wstring::npos);  // never a Saturday
        out.clear();
        RunEscapeTool(L"a\"b\r\nc", kEscJson, out, status);
        failures += expect(out == L"a\\\"b\\nc");
        out.clear();
        RunPasswordTool(L"24 3", kPwdStrong, out, status);
        failures += expect(out.size() == 24 * 3 + 4);
    }
    // Scintilla document editors answer the RichEdit messages the program
    // uses in UTF-16 positions with '\r' line breaks (00a_scintilla_editor.cpp).
    {
        HWND host = CreateWindowExW(0, L"STATIC", nullptr, WS_POPUP, 0, 0, 400, 300, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        HWND sci = host ? CreateScintillaEditor(host, GetModuleHandleW(nullptr)) : nullptr;
        failures += expect(sci != nullptr && IsScintillaEditor(sci));
        if (sci) {
            const WNDPROC previous = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(sci, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(Guarded<EditorProc>)));
            g_editorProcs[sci] = previous;
            MoveWindow(sci, 0, 0, 400, 300, FALSE);
            const std::wstring source = L"第一行 line\r\n第二行 \U0001F600 end\nthird";
            const std::wstring stored = L"第一行 line\r第二行 \U0001F600 end\rthird";  // one '\r' per break
            SetWindowTextW(sci, source.c_str());
            failures += expect(GetEditorRawText(sci) == stored);
            failures += expect(EditorTextLength(sci) == static_cast<LONG>(stored.size()));
            failures += expect(GetWindowTextLengthW(sci) == static_cast<int>(stored.size()) + 2);  // CR LF like RichEdit
            failures += expect(GetWindowTextValue(sci) == L"第一行 line\r\n第二行 \U0001F600 end\r\nthird");
            const LONG secondLine = static_cast<LONG>(stored.find(L'\r')) + 1;
            failures += expect(SendMessageW(sci, EM_LINEINDEX, 1, 0) == secondLine);
            const LONG emoji = static_cast<LONG>(stored.find(L"\U0001F600"));
            failures += expect(SendMessageW(sci, EM_EXLINEFROMCHAR, 0, emoji) == 1);
            failures += expect(SendMessageW(sci, EM_GETLINECOUNT, 0, 0) == 3);
            failures += expect(EditorTextRange(sci, emoji - 1, emoji + 3) == L" \U0001F600 ");
            SendMessageW(sci, EM_SETSEL, emoji + 2, emoji);  // made backwards over the surrogate pair
            CHARRANGE range{};
            SendMessageW(sci, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&range));
            failures += expect(range.cpMin == emoji && range.cpMax == emoji + 2 && CaptureSelection(sci).caretAtStart);
            FINDTEXTEXW find{{0, -1}, L"END", {}};
            failures += expect(SendMessageW(sci, EM_FINDTEXTEXW, FR_DOWN, reinterpret_cast<LPARAM>(&find)) == static_cast<LONG>(stored.find(L"end")) &&
                find.chrgText.cpMax == find.chrgText.cpMin + 3);
            FINDTEXTEXW back{{static_cast<LONG>(stored.size()), 0}, L"行", {}};
            failures += expect(SendMessageW(sci, EM_FINDTEXTEXW, 0, reinterpret_cast<LPARAM>(&back)) == static_cast<LONG>(stored.rfind(L"行")));
            SendMessageW(sci, EM_SETSEL, emoji, emoji + 2);
            SendMessageW(sci, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"笑\n"));
            failures += expect(GetEditorRawText(sci) == L"第一行 line\r第二行 笑\r end\rthird");
            SendMessageW(sci, EM_UNDO, 0, 0);
            failures += expect(GetEditorRawText(sci) == stored);
            failures += expect(SciEncodeUtf8(sci, 1, false) == WideToUtf8(L"第一行 line\n第二行 \U0001F600 end\nthird"));
            SendMessageW(sci, EM_SETMODIFY, FALSE, 0);
            failures += expect(SendMessageW(sci, EM_GETMODIFY, 0, 0) == 0);
            DestroyWindow(sci);
        }
        if (host) DestroyWindow(host);
        // Large UTF-8 files are read as bytes, line breaks made '\r'.
        const fs::path file = fs::temp_directory_path() / L"mcnotepad-selftest-utf8.txt";
        { std::ofstream out(file, std::ios::binary); out << "\xEF\xBB\xBF" << "a\nb\r\nc"; }
        std::vector<char> bytes;
        int encoding = -1, lineEnding = -1;
        failures += expect(SciReadUtf8File(file, bytes, encoding, lineEnding) && std::string(bytes.begin(), bytes.end()) == "a\rb\rc" &&
            encoding == 1 && lineEnding == 1);
        { std::ofstream out(file, std::ios::binary); out << "\xC4\xE3\xBA\xC3"; }  // GBK, not UTF-8
        failures += expect(!SciReadUtf8File(file, bytes, encoding, lineEnding));
        std::error_code removeError;
        fs::remove(file, removeError);
    }
    // Large insertions go through EM_STREAMIN (EM_REPLACESEL takes minutes
    // at 20 MB) and must still behave like it: replace the selection, keep the
    // text exactly, and undo in one step.
    {
        HWND edit = CreateWindowExW(0, L"RICHEDIT50W", nullptr, WS_POPUP | ES_MULTILINE, 0, 0, 300, 200, nullptr, nullptr, nullptr, nullptr);
        if (edit) {
            SendMessageW(edit, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
            SETTEXTEX set{ST_DEFAULT, 1200};
            SendMessageW(edit, EM_SETTEXTEX, reinterpret_cast<WPARAM>(&set), reinterpret_cast<LPARAM>(L"head\rmiddle\rtail"));
            std::wstring big;
            for (int i = 0; big.size() < kStreamedInsertChars + 1000; ++i) big += L"第 " + std::to_wstring(i) + L" 行 line\r";
            SendMessageW(edit, EM_SETSEL, 5, 11);  // "middle"
            ReplaceEditorSelection(edit, big);
            const std::wstring after = GetEditorRawText(edit);
            failures += expect(after == L"head\r" + big + L"\rtail");
            SendMessageW(edit, EM_UNDO, 0, 0);
            failures += expect(GetEditorRawText(edit) == L"head\rmiddle\rtail");
            DestroyWindow(edit);
        }
    }
    // The bundled programming fonts load (they are copied next to the exe).
    {
        LoadBundledFonts();
        failures += expect(g_bundledFonts.size() >= 11 && IsBundledFont(L"JetBrains Mono") && IsBundledFont(L"Fira Code") &&
            IsBundledFont(L"Helix Mono"));
        HDC dc = GetDC(nullptr);
        for (const wchar_t* family : {L"Maple Mono", L"Helix Mono"}) {
            HFONT font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, family);
            HGDIOBJ previous = SelectObject(dc, font);
            wchar_t face[LF_FACESIZE]{};
            GetTextFaceW(dc, LF_FACESIZE, face);
            failures += expect(std::wstring(face) == family);  // really used, not a substitute
            SelectObject(dc, previous);
            DeleteObject(font);
        }
        ReleaseDC(nullptr, dc);
    }
    // An exception escaping a window procedure is caught, not fatal.
    {
        struct Thrower {
            static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM) { throw std::invalid_argument("test"); }
        };
        const int before = g_unexpectedExceptions;
        const LRESULT result = Guarded<Thrower::Proc>(nullptr, WM_COMMAND, 0, 0);
        failures += expect(result == 0 && g_unexpectedExceptions == before + 1);
    }
    // Atomic save keeps attributes and hard links and leaves no temp files.
    {
        wchar_t tempRoot[MAX_PATH]{};
        GetTempPathW(MAX_PATH, tempRoot);
        const fs::path folder = fs::path(tempRoot) / (L"mcnotepad-selftest-" + std::to_wstring(GetCurrentProcessId()));
        std::error_code error;
        fs::create_directories(folder, error);
        const fs::path hidden = folder / L"hidden.txt";
        failures += expect(WriteAtomicFile(hidden, "one"));
        SetFileAttributesW(hidden.c_str(), FILE_ATTRIBUTE_HIDDEN);
        failures += expect(WriteAtomicFile(hidden, "two"));
        failures += expect((GetFileAttributesW(hidden.c_str()) & FILE_ATTRIBUTE_HIDDEN) != 0);
        std::vector<char> read;
        failures += expect(ReadBinaryFile(hidden, read) && std::string(read.begin(), read.end()) == "two");
        const fs::path linked = folder / L"linked.txt";
        if (CreateHardLinkW(linked.c_str(), hidden.c_str(), nullptr)) {
            failures += expect(WriteAtomicFile(hidden, "three"));
            failures += expect(ReadBinaryFile(linked, read) && std::string(read.begin(), read.end()) == "three");
        }
        size_t leftovers = 0;
        for (const auto& entry : fs::directory_iterator(folder, error)) leftovers += entry.path().extension() == L".tmp";
        failures += expect(leftovers == 0);
        SetFileAttributesW(hidden.c_str(), FILE_ATTRIBUTE_NORMAL);
        fs::remove_all(folder, error);
    }
    return failures == 0 ? 0 : 1;
}

} // namespace


int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int showCommand) {
    (void)commandLine;
    g_app.instance = instance;
    InitializeShortcutBindings();

    if (commandLine != nullptr && wcsstr(commandLine, L"--self-test") != nullptr) {
        return RunSelfTests();
    }

    // Kept open for the lifetime of the process; the OS releases it on exit.
    HANDLE singleInstance = CreateMutexW(nullptr, FALSE, SingleInstanceMutexName().c_str());
    if (singleInstance != nullptr && GetLastError() == ERROR_ALREADY_EXISTS) {
        ForwardToRunningInstance();
        CloseHandle(singleInstance);
        return 0;
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    g_app.findReplaceMessage = RegisterWindowMessageW(FINDMSGSTRING);
    InitializeStorage();
    LoadBundledFonts();  // before any editor font is created

    INITCOMMONCONTROLSEX commonControls{};
    commonControls.dwSize = sizeof(commonControls);
    commonControls.dwICC = ICC_TAB_CLASSES | ICC_STANDARD_CLASSES | ICC_TREEVIEW_CLASSES | ICC_LISTVIEW_CLASSES;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);  // folder picker
    InitCommonControlsEx(&commonControls);

    WNDCLASSW gutterClass{};
    gutterClass.hInstance = instance;
    gutterClass.lpfnWndProc = Guarded<GutterProc>;
    gutterClass.lpszClassName = L"MCGutter";
    gutterClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    gutterClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassW(&gutterClass);

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.hInstance = instance;
    windowClass.lpfnWndProc = Guarded<WindowProc>;
    windowClass.lpszClassName = kWindowClass;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_MCNOTEPAD));
    windowClass.hIconSm = windowClass.hIcon;
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);

    if (!RegisterClassExW(&windowClass)) {
        MessageBoxW(nullptr, L"窗口注册失败。", kWindowTitle, MB_ICONERROR);
        RemoveRunningMarker();
        return 1;
    }

    HWND window = CreateWindowExW(
        WS_EX_ACCEPTFILES,
        kWindowClass,
        kWindowTitle,
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        MulDiv(1100, static_cast<int>(GetDpiForSystem()), 96),
        MulDiv(760, static_cast<int>(GetDpiForSystem()), 96),
        nullptr,
        nullptr,
        instance,
        nullptr);

    if (!window) {
        MessageBoxW(nullptr, L"主窗口创建失败。", kWindowTitle, MB_ICONERROR);
        RemoveRunningMarker();
        return 1;
    }

    // Restore the previous size/position, but only if it is still on a monitor.
    if (g_app.hasSavedWindow && MonitorFromRect(&g_app.savedWindowRect, MONITOR_DEFAULTTONULL) != nullptr) {
        WINDOWPLACEMENT placement{};
        placement.length = sizeof(placement);
        GetWindowPlacement(window, &placement);
        placement.rcNormalPosition = g_app.savedWindowRect;
        placement.showCmd = g_app.savedWindowMaximized ? SW_SHOWMAXIMIZED
            : (showCommand == SW_SHOWMINIMIZED || showCommand == SW_MINIMIZE ? showCommand : SW_SHOWNORMAL);
        SetWindowPlacement(window, &placement);
    } else {
        ShowWindow(window, showCommand);
    }
    UpdateWindow(window);
    // The session was restored before the window was visible: colour and
    // preview the active tab now that they can be shown.
    if (TabDocument* active = ActiveDocument()) SyntaxColorVisible(*active);
    UpdatePreviewForActiveTab();
    UpdateTrayIcon();
    if (g_app.toolboxVisible) ToggleToolbox(true);
    if (g_app.fileTreeVisible) {
        g_app.fileTreeVisible = false;
        ShowFileTree(true);
    }
    OpenCommandLineFiles();
    PostMessageW(window, kMessageCheckExternalChanges, 0, 0);

    RebuildAccelerators();
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        // Modeless dialogs first: gives them Tab/Enter/Esc handling and keeps the
        // main window's Ctrl+C/V/Z accelerators from hijacking their text boxes.
        // Search panel: app shortcuts first (edit commands are routed to its
        // text boxes), then Tab/Enter/Esc dialog navigation.
        if ((g_app.searchPanel && IsChild(g_app.searchPanel, message.hwnd)) || (g_app.toolboxPanel && IsChild(g_app.toolboxPanel, message.hwnd))) {
            if (TranslateAcceleratorW(window, g_accelerators, &message)) continue;
            HWND panel = g_app.toolboxPanel && IsChild(g_app.toolboxPanel, message.hwnd) ? g_app.toolboxPanel : g_app.searchPanel;
            // Enter belongs to the multi-line boxes.
            wchar_t klass[16]{};
            GetClassNameW(message.hwnd, klass, 16);
            const bool multilineEnter = message.message == WM_KEYDOWN && message.wParam == VK_RETURN && _wcsicmp(klass, L"Edit") == 0 &&
                (GetWindowLongW(message.hwnd, GWL_STYLE) & ES_MULTILINE);
            if (!multilineEnter && IsDialogMessageW(panel, &message)) continue;
            TranslateMessage(&message);
            DispatchMessageW(&message);
            continue;
        }
        // Compare / log windows: their own keys, dialog navigation, no main accelerators.
        if (HWND root = GetAncestor(message.hwnd, GA_ROOT);
            root && std::find(g_toolWindows.begin(), g_toolWindows.end(), root) != g_toolWindows.end()) {
            if (!IsWindow(root)) continue;
            if (message.message == WM_KEYDOWN && ToolWindowKey(root, message.wParam)) continue;
            if (IsDialogMessageW(root, &message)) continue;
            TranslateMessage(&message);
            DispatchMessageW(&message);
            continue;
        }
        // File tree: F2, Del, Enter and typing belong to the tree; Ctrl shortcuts stay global.
        if (g_app.fileTreePanel && IsChild(g_app.fileTreePanel, message.hwnd)) {
            const bool control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (control && TranslateAcceleratorW(window, g_accelerators, &message)) continue;
            TranslateMessage(&message);
            DispatchMessageW(&message);
            continue;
        }
        g_toolWindows.erase(std::remove_if(g_toolWindows.begin(), g_toolWindows.end(), [](HWND w) { return !IsWindow(w); }), g_toolWindows.end());
        bool handled = false;
        for (HWND dialog : {g_app.findDialog, g_app.gotoWindow, g_app.settingsWindow}) {
            if (dialog && IsWindow(dialog) && IsDialogMessageW(dialog, &message)) {
                handled = true;
                break;
            }
        }
        if (handled) continue;
        if (!TranslateAcceleratorW(window, g_accelerators, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (g_accelerators) {
        DestroyAcceleratorTable(g_accelerators);
        g_accelerators = nullptr;
    }

    return static_cast<int>(message.wParam);
}

