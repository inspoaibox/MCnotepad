// ===========================================================================
// File tree: a panel on the left that shows one folder. Folders load when
// they are opened; a watcher refreshes the tree when files appear, vanish
// or are renamed on disk.
// ===========================================================================

constexpr UINT kMessageTreeChanged = WM_APP + 8;   // the watcher saw a change
constexpr UINT kMessageTreeRefresh = WM_APP + 9;   // rebuild now (posted from notifications)
constexpr int kTreeHeaderHeight = 30;
constexpr int kTreeOpenButton = 50501;
constexpr LPARAM kTreeFile = 0, kTreeFolder = 1, kTreeFolderLoaded = 2;

struct FileTreeState {
    HWND tree = nullptr, openButton = nullptr;
    bool dragging = false;
    int dragStartX = 0, dragStartWidth = 0;
    std::thread watcher;
    HANDLE stopEvent = nullptr;
    std::wstring watchedRoot;
    HIMAGELIST icons = nullptr;
    std::unordered_map<std::wstring, int> iconByExtension;
    int folderIcon = -1;
    bool revealing = false;
};
FileTreeState g_fileTree;

std::wstring FileTreeItemText(HTREEITEM item) {
    wchar_t buffer[MAX_PATH * 2]{};
    TVITEMW info{};
    info.mask = TVIF_TEXT | TVIF_HANDLE;
    info.hItem = item;
    info.pszText = buffer;
    info.cchTextMax = static_cast<int>(std::size(buffer));
    TreeView_GetItem(g_fileTree.tree, &info);
    return buffer;
}

LPARAM FileTreeItemKind(HTREEITEM item) {
    TVITEMW info{};
    info.mask = TVIF_PARAM | TVIF_HANDLE;
    info.hItem = item;
    TreeView_GetItem(g_fileTree.tree, &info);
    return info.lParam;
}

void FileTreeSetKind(HTREEITEM item, LPARAM kind) {
    TVITEMW info{};
    info.mask = TVIF_PARAM | TVIF_HANDLE;
    info.hItem = item;
    info.lParam = kind;
    TreeView_SetItem(g_fileTree.tree, &info);
}

// Full path of an item: the root folder plus the names on the way down.
std::wstring FileTreeItemPath(HTREEITEM item) {
    if (!item) return {};
    std::vector<std::wstring> names;
    HTREEITEM root = TreeView_GetRoot(g_fileTree.tree);
    for (HTREEITEM at = item; at && at != root; at = TreeView_GetParent(g_fileTree.tree, at)) names.push_back(FileTreeItemText(at));
    std::wstring path = g_app.fileTreeRoot;
    for (auto name = names.rbegin(); name != names.rend(); ++name) {
        if (!path.empty() && path.back() != L'\\') path += L'\\';
        path += *name;
    }
    return path;
}

int FileTreeIcon(const std::wstring& name, bool folder) {
    if (folder && g_fileTree.folderIcon >= 0) return g_fileTree.folderIcon;
    std::wstring extension;
    if (!folder) {
        const size_t dot = name.rfind(L'.');
        extension = dot == std::wstring::npos ? L"" : name.substr(dot);
        for (wchar_t& c : extension) c = static_cast<wchar_t>(towlower(c));
        const auto cached = g_fileTree.iconByExtension.find(extension);
        if (cached != g_fileTree.iconByExtension.end()) return cached->second;
    }
    SHFILEINFOW info{};
    const HIMAGELIST list = reinterpret_cast<HIMAGELIST>(SHGetFileInfoW(folder ? L"folder" : (L"file" + extension).c_str(),
        folder ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, &info, sizeof(info),
        SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES));
    if (list && !g_fileTree.icons) {
        g_fileTree.icons = list;  // the system list: shared, never destroyed here
        TreeView_SetImageList(g_fileTree.tree, list, TVSIL_NORMAL);
    }
    if (folder) g_fileTree.folderIcon = info.iIcon;
    else g_fileTree.iconByExtension[extension] = info.iIcon;
    return info.iIcon;
}

HTREEITEM FileTreeInsert(HTREEITEM parent, const std::wstring& name, bool folder) {
    TVINSERTSTRUCTW insert{};
    insert.hParent = parent;
    insert.hInsertAfter = TVI_LAST;
    insert.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_CHILDREN | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    insert.item.pszText = const_cast<wchar_t*>(name.c_str());
    insert.item.lParam = folder ? kTreeFolder : kTreeFile;
    insert.item.cChildren = folder ? 1 : 0;
    insert.item.iImage = insert.item.iSelectedImage = FileTreeIcon(name, folder);
    return TreeView_InsertItem(g_fileTree.tree, &insert);
}

// Fills a folder item with its content: folders first, names in natural order.
void FileTreePopulate(HTREEITEM item) {
    if (FileTreeItemKind(item) != kTreeFolder) return;
    FileTreeSetKind(item, kTreeFolderLoaded);
    const std::wstring folder = FileTreeItemPath(item);
    std::vector<std::wstring> folders, files;
    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileExW((folder + L"\\*").c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring name = data.cFileName;
            if (name == L"." || name == L"..") continue;
            ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? folders : files).push_back(name);
        } while (FindNextFileW(find, &data) && folders.size() + files.size() < 5000);
        FindClose(find);
    }
    const auto natural = [](const std::wstring& a, const std::wstring& b) { return StrCmpLogicalW(a.c_str(), b.c_str()) < 0; };
    std::sort(folders.begin(), folders.end(), natural);
    std::sort(files.begin(), files.end(), natural);
    for (const std::wstring& name : folders) FileTreeInsert(item, name, true);
    for (const std::wstring& name : files) FileTreeInsert(item, name, false);
    if (folders.empty() && files.empty()) {
        TVITEMW info{};
        info.mask = TVIF_CHILDREN | TVIF_HANDLE;
        info.hItem = item;
        info.cChildren = 0;
        TreeView_SetItem(g_fileTree.tree, &info);
    }
}

bool FileTreeUnderRoot(const std::wstring& path, std::wstring& relative) {
    const std::wstring& root = g_app.fileTreeRoot;
    if (root.empty() || path.size() < root.size() || _wcsnicmp(path.c_str(), root.c_str(), root.size()) != 0) return false;
    if (path.size() == root.size()) { relative.clear(); return true; }
    const bool rootEndsWithSlash = root.back() == L'\\';
    if (!rootEndsWithSlash && path[root.size()] != L'\\') return false;
    relative = path.substr(root.size() + (rootEndsWithSlash ? 0 : 1));
    return true;
}

// The item of a path below the root; folders on the way are loaded if asked.
HTREEITEM FileTreeFind(const std::wstring& path, bool load) {
    std::wstring relative;
    if (!g_fileTree.tree || !FileTreeUnderRoot(path, relative)) return nullptr;
    HTREEITEM item = TreeView_GetRoot(g_fileTree.tree);
    for (size_t start = 0; item && start < relative.size();) {
        size_t end = relative.find(L'\\', start);
        if (end == std::wstring::npos) end = relative.size();
        const std::wstring name = relative.substr(start, end - start);
        start = end + 1;
        if (name.empty()) continue;
        if (FileTreeItemKind(item) == kTreeFolder) {
            if (!load) return nullptr;
            FileTreePopulate(item);
        }
        HTREEITEM child = TreeView_GetChild(g_fileTree.tree, item);
        while (child && _wcsicmp(FileTreeItemText(child).c_str(), name.c_str()) != 0) child = TreeView_GetNextSibling(g_fileTree.tree, child);
        item = child;
    }
    return item;
}

void FileTreeCollectExpanded(HTREEITEM item, std::vector<std::wstring>& paths) {
    for (HTREEITEM child = TreeView_GetChild(g_fileTree.tree, item); child; child = TreeView_GetNextSibling(g_fileTree.tree, child)) {
        if ((TreeView_GetItemState(g_fileTree.tree, child, TVIS_EXPANDED) & TVIS_EXPANDED) == 0) continue;
        paths.push_back(FileTreeItemPath(child));
        FileTreeCollectExpanded(child, paths);
    }
}

void FileTreeStopWatching() {
    if (g_fileTree.stopEvent) SetEvent(g_fileTree.stopEvent);
    if (g_fileTree.watcher.joinable()) g_fileTree.watcher.join();
    if (g_fileTree.stopEvent) CloseHandle(g_fileTree.stopEvent);
    g_fileTree.stopEvent = nullptr;
    g_fileTree.watchedRoot.clear();
}

void FileTreeWatch() {
    const bool wanted = g_app.fileTreeVisible && !g_app.fileTreeRoot.empty();
    if (wanted && g_fileTree.watchedRoot == g_app.fileTreeRoot) return;
    FileTreeStopWatching();
    if (!wanted) return;
    HANDLE change = FindFirstChangeNotificationW(g_app.fileTreeRoot.c_str(), TRUE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME);
    if (change == INVALID_HANDLE_VALUE) return;
    g_fileTree.stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_fileTree.watchedRoot = g_app.fileTreeRoot;
    g_fileTree.watcher = std::thread([change, stop = g_fileTree.stopEvent, panel = g_app.fileTreePanel] {
        const HANDLE handles[2] = {stop, change};
        while (WaitForMultipleObjects(2, handles, FALSE, INFINITE) == WAIT_OBJECT_0 + 1) {
            PostMessageW(panel, kMessageTreeChanged, 0, 0);
            if (!FindNextChangeNotification(change)) break;
        }
        FindCloseChangeNotification(change);
    });
}

// Rebuilds the tree, keeping open folders open and the selection in place.
void FileTreeRefresh() {
    HWND tree = g_fileTree.tree;
    if (!tree) return;
    std::vector<std::wstring> expanded;
    std::wstring selected, top;
    if (HTREEITEM root = TreeView_GetRoot(tree)) {
        FileTreeCollectExpanded(root, expanded);
        selected = FileTreeItemPath(TreeView_GetSelection(tree));
        top = FileTreeItemPath(TreeView_GetFirstVisible(tree));
    }
    SendMessageW(tree, WM_SETREDRAW, FALSE, 0);
    g_fileTree.revealing = true;
    TreeView_DeleteAllItems(tree);
    const bool hasRoot = !g_app.fileTreeRoot.empty() && GetFileAttributesW(g_app.fileTreeRoot.c_str()) != INVALID_FILE_ATTRIBUTES;
    if (hasRoot) {
        std::wstring name = fs::path(g_app.fileTreeRoot).filename().wstring();
        if (name.empty()) name = g_app.fileTreeRoot;
        HTREEITEM root = FileTreeInsert(TVI_ROOT, name, true);
        FileTreePopulate(root);
        TreeView_Expand(tree, root, TVE_EXPAND);
        for (const std::wstring& path : expanded) {
            if (HTREEITEM item = FileTreeFind(path, true)) {
                if (FileTreeItemKind(item) == kTreeFolder) FileTreePopulate(item);
                TreeView_Expand(tree, item, TVE_EXPAND);
            }
        }
        if (HTREEITEM item = selected.empty() ? nullptr : FileTreeFind(selected, false)) TreeView_SelectItem(tree, item);
        if (HTREEITEM item = top.empty() ? nullptr : FileTreeFind(top, false)) TreeView_SelectSetFirstVisible(tree, item);
    }
    g_fileTree.revealing = false;
    SendMessageW(tree, WM_SETREDRAW, TRUE, 0);
    ShowWindow(tree, hasRoot ? SW_SHOW : SW_HIDE);
    ShowWindow(g_fileTree.openButton, hasRoot ? SW_HIDE : SW_SHOW);
    InvalidateRect(g_app.fileTreePanel, nullptr, TRUE);
}

// Selects the active tab's file in the tree (opening the folders above it).
void FileTreeRevealActive() {
    if (!g_app.fileTreeVisible || !g_fileTree.tree || g_app.fileTreeRoot.empty()) return;
    const TabDocument* document = ActiveDocument();
    if (!document || document->path.empty()) return;
    HTREEITEM item = FileTreeFind(document->path, true);
    if (!item || item == TreeView_GetSelection(g_fileTree.tree)) return;
    g_fileTree.revealing = true;
    TreeView_SelectItem(g_fileTree.tree, item);
    TreeView_EnsureVisible(g_fileTree.tree, item);
    g_fileTree.revealing = false;
}

void FileTreeApplyTheme() {
    HWND tree = g_fileTree.tree;
    if (!tree) return;
    const ThemePalette& palette = CurrentPalette();
    SetWindowTheme(tree, g_app.darkTheme ? L"DarkMode_Explorer" : L"Explorer", nullptr);
    TreeView_SetBkColor(tree, palette.panelBackground);
    TreeView_SetTextColor(tree, palette.toolbarText);
    TreeView_SetLineColor(tree, palette.panelBorder);
    SendMessageW(tree, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
    TreeView_SetItemHeight(tree, Scale(24));
    if (g_fileTree.openButton) {
        SendMessageW(g_fileTree.openButton, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
        ThemePushButtons({g_fileTree.openButton});
    }
    InvalidateRect(g_app.fileTreePanel, nullptr, TRUE);
}

void FileTreeSetRoot(const std::wstring& folder) {
    std::wstring root = folder;
    while (root.size() > 3 && (root.back() == L'\\' || root.back() == L'/')) root.pop_back();
    g_app.fileTreeRoot = root;
    g_app.stateDirty = true;
    if (g_fileTree.tree) TreeView_DeleteAllItems(g_fileTree.tree);
    FileTreeRefresh();
    FileTreeWatch();
    FileTreeRevealActive();
}

void FileTreeChooseFolder() {
    IFileOpenDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) return;
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dialog->SetTitle(L"打开文件夹");
    std::wstring start = g_app.fileTreeRoot;
    if (start.empty()) if (const TabDocument* document = ActiveDocument(); document && !document->path.empty()) start = fs::path(document->path).parent_path().wstring();
    IShellItem* current = nullptr;
    if (!start.empty() && SUCCEEDED(SHCreateItemFromParsingName(start.c_str(), nullptr, IID_PPV_ARGS(&current)))) { dialog->SetFolder(current); current->Release(); }
    std::wstring chosen;
    if (SUCCEEDED(dialog->Show(g_app.window))) {
        IShellItem* result = nullptr;
        if (SUCCEEDED(dialog->GetResult(&result))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(result->GetDisplayName(SIGDN_FILESYSPATH, &path))) { chosen = path; CoTaskMemFree(path); }
            result->Release();
        }
    }
    dialog->Release();
    if (chosen.empty()) return;
    ShowFileTree(true);
    FileTreeSetRoot(chosen);
}

bool FileTreeValidName(const std::wstring& name) {
    return !name.empty() && name != L"." && name != L".." && name.find_first_of(L"\\/:*?\"<>|") == std::wstring::npos &&
        name.back() != L' ' && name.back() != L'.';
}

// The folder a new file goes into: the item if it is a folder, else its parent.
std::wstring FileTreeFolderOf(HTREEITEM item) {
    if (!item) return g_app.fileTreeRoot;
    if (FileTreeItemKind(item) != kTreeFile) return FileTreeItemPath(item);
    return FileTreeItemPath(TreeView_GetParent(g_fileTree.tree, item));
}

void FileTreeCreate(HTREEITEM item, bool folder) {
    const std::wstring parent = FileTreeFolderOf(item);
    if (parent.empty()) return;
    std::vector<std::wstring> values{L""};
    if (!PromptForText(folder ? L"新建文件夹" : L"新建文件", {folder ? L"文件夹名称" : L"文件名（含扩展名）"}, values)) return;
    const std::wstring name = TrimCopy(values[0]);
    if (!FileTreeValidName(name)) { MessageBoxW(g_app.window, L"名称不能为空，也不能包含 \\ / : * ? \" < > |", kWindowTitle, MB_ICONWARNING); return; }
    const std::wstring path = parent + L"\\" + name;
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) { MessageBoxW(g_app.window, L"已存在同名的文件或文件夹。", kWindowTitle, MB_ICONWARNING); return; }
    bool created = false;
    if (folder) created = CreateDirectoryW(path.c_str(), nullptr) != 0;
    else {
        HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        created = file != INVALID_HANDLE_VALUE;
        if (created) CloseHandle(file);
    }
    if (!created) { MessageBoxW(g_app.window, (L"无法创建：" + RenameErrorText()).c_str(), kWindowTitle, MB_ICONWARNING); return; }
    FileTreeRefresh();
    if (HTREEITEM made = FileTreeFind(path, true)) {
        TreeView_SelectItem(g_fileTree.tree, made);
        TreeView_EnsureVisible(g_fileTree.tree, made);
    }
    if (!folder) OpenFileInNewTab(path);
}

void FileTreeDelete(HTREEITEM item) {
    if (!item || item == TreeView_GetRoot(g_fileTree.tree)) return;
    const std::wstring path = FileTreeItemPath(item);
    const bool folder = FileTreeItemKind(item) != kTreeFile;
    const std::wstring question = std::wstring(L"把") + (folder ? L"文件夹“" : L"文件“") + FileTreeItemText(item) + L"”移到回收站？" +
        (folder ? L"\n\n文件夹里的所有内容会一起移走。" : L"");
    if (MessageBoxW(g_app.window, question.c_str(), kWindowTitle, MB_ICONQUESTION | MB_OKCANCEL | MB_DEFBUTTON2) != IDOK) return;
    if (!MoveToRecycleBin(path)) MessageBoxW(g_app.window, L"无法移到回收站，文件可能正被占用。", kWindowTitle, MB_ICONWARNING);
    FileTreeRefresh();
}

// Renames on disk; open tabs of the file (or of files in the folder) follow.
bool FileTreeRename(HTREEITEM item, const std::wstring& newName) {
    const std::wstring oldPath = FileTreeItemPath(item);
    const std::wstring name = TrimCopy(newName);
    if (name == FileTreeItemText(item)) return false;
    if (!FileTreeValidName(name)) { MessageBoxW(g_app.window, L"名称不能为空，也不能包含 \\ / : * ? \" < > |", kWindowTitle, MB_ICONWARNING); return false; }
    const std::wstring newPath = fs::path(oldPath).parent_path().wstring() + L"\\" + name;
    const bool caseOnly = _wcsicmp(oldPath.c_str(), newPath.c_str()) == 0;
    if (!caseOnly && GetFileAttributesW(newPath.c_str()) != INVALID_FILE_ATTRIBUTES) { MessageBoxW(g_app.window, L"已存在同名的文件或文件夹。", kWindowTitle, MB_ICONWARNING); return false; }
    if (!MoveFileExW(oldPath.c_str(), newPath.c_str(), 0)) {
        MessageBoxW(g_app.window, (L"无法重命名：" + RenameErrorText()).c_str(), kWindowTitle, MB_ICONWARNING);
        return false;
    }
    std::vector<RenameUndo> pairs;
    for (const TabDocument& document : g_app.documents) {
        if (document.path.empty()) continue;
        if (_wcsicmp(document.path.c_str(), oldPath.c_str()) == 0) pairs.push_back({document.path, newPath});
        else if (document.path.size() > oldPath.size() + 1 && document.path[oldPath.size()] == L'\\' &&
                 _wcsnicmp(document.path.c_str(), oldPath.c_str(), oldPath.size()) == 0) {
            pairs.push_back({document.path, newPath + document.path.substr(oldPath.size())});
        }
    }
    if (!pairs.empty()) RenameFollowTabs(pairs);
    return true;
}

void FileTreeOpenItem(HTREEITEM item) {
    if (!item || FileTreeItemKind(item) != kTreeFile) return;
    const std::wstring path = FileTreeItemPath(item);
    if (!OpenFileInNewTab(path)) ShowNotice(L"无法打开 " + FileTreeItemText(item));
}

void FileTreeContextMenu(HTREEITEM item, POINT screen) {
    HWND tree = g_fileTree.tree;
    const bool isRoot = item != nullptr && item == TreeView_GetRoot(tree);
    const bool file = item != nullptr && FileTreeItemKind(item) == kTreeFile;
    HMENU menu = CreatePopupMenu();
    if (file) {
        AppendMenuW(menu, MF_STRING, 1, L"打开");
        AppendMenuW(menu, MF_STRING, 12, L"在分屏另一侧打开");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    }
    AppendMenuW(menu, MF_STRING, 2, L"新建文件...");
    AppendMenuW(menu, MF_STRING, 3, L"新建文件夹...");
    if (item && !isRoot) {
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, 4, L"重命名\tF2");
        AppendMenuW(menu, MF_STRING, 5, L"删除（移到回收站）\tDel");
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    if (item) {
        AppendMenuW(menu, MF_STRING, 6, L"复制路径");
        if (!isRoot) AppendMenuW(menu, MF_STRING, 7, L"复制相对路径");
        AppendMenuW(menu, MF_STRING, 8, L"在资源管理器中显示");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    }
    AppendMenuW(menu, MF_STRING, 9, L"刷新\tF5");
    AppendMenuW(menu, MF_STRING, 10, L"打开其他文件夹...");
    AppendMenuW(menu, MF_STRING, 11, L"关闭文件夹");
    const int command = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screen.x, screen.y, g_app.window, nullptr);
    DestroyMenu(menu);
    const std::wstring path = item ? FileTreeItemPath(item) : g_app.fileTreeRoot;
    switch (command) {
    case 1: FileTreeOpenItem(item); break;
    case 12: {
        const int before = g_app.activeIndex;
        if (OpenFileInNewTab(path) && before >= 0 && before != g_app.activeIndex && before < static_cast<int>(g_app.documents.size())) {
            const int opened = g_app.activeIndex;
            SelectTab(before);
            SplitShowTab(opened);
        }
        break;
    }
    case 2: FileTreeCreate(item, false); break;
    case 3: FileTreeCreate(item, true); break;
    case 4: TreeView_EditLabel(tree, item); break;
    case 5: FileTreeDelete(item); break;
    case 6: CopyTextToClipboard(path); break;
    case 7: {
        std::wstring relative;
        if (FileTreeUnderRoot(path, relative)) CopyTextToClipboard(relative);
        break;
    }
    case 8:
        ShellExecuteW(g_app.window, L"open", L"explorer.exe", (isRoot ? L"\"" + path + L"\"" : L"/select,\"" + path + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
        break;
    case 9: FileTreeRefresh(); break;
    case 10: FileTreeChooseFolder(); break;
    case 11: FileTreeSetRoot(L""); break;
    default: break;
    }
}

LRESULT CALLBACK FileTreePanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        g_fileTree.tree = CreateWindowExW(0, WC_TREEVIEWW, nullptr,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASBUTTONS | TVS_SHOWSELALWAYS | TVS_EDITLABELS | TVS_FULLROWSELECT | TVS_NOHSCROLL,
            0, 0, 0, 0, panel, nullptr, g_app.instance, nullptr);
        TreeView_SetExtendedStyle(g_fileTree.tree, TVS_EX_DOUBLEBUFFER, TVS_EX_DOUBLEBUFFER);
        g_fileTree.openButton = CreateWindowExW(0, L"BUTTON", L"打开文件夹...", WS_CHILD | WS_TABSTOP,
            0, 0, 0, 0, panel, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kTreeOpenButton)), g_app.instance, nullptr);
        return 0;
    case WM_SIZE: {
        const int width = LOWORD(lParam), height = HIWORD(lParam), header = Scale(kTreeHeaderHeight), edge = Scale(4);
        MoveWindow(g_fileTree.tree, 0, header, std::max(0, width - edge), std::max(0, height - header), TRUE);
        MoveWindow(g_fileTree.openButton, Scale(16), header + Scale(44), std::max(0, std::min(Scale(150), width - Scale(32))), Scale(30), TRUE);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(panel, &paint);
        RECT client{};
        GetClientRect(panel, &client);
        const ThemePalette& palette = CurrentPalette();
        HBRUSH background = CreateSolidBrush(palette.panelBackground);
        FillRect(dc, &client, background);
        DeleteObject(background);
        HBRUSH border = CreateSolidBrush(palette.panelBorder);
        RECT line{client.right - 1, 0, client.right, client.bottom};
        FillRect(dc, &line, border);
        RECT under{0, Scale(kTreeHeaderHeight) - 1, client.right, Scale(kTreeHeaderHeight)};
        FillRect(dc, &under, border);
        DeleteObject(border);
        HGDIOBJ oldFont = SelectObject(dc, g_app.uiFont);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, palette.statusText);
        RECT title{Scale(12), 0, client.right - Scale(8), Scale(kTreeHeaderHeight) - 1};
        const std::wstring text = g_app.fileTreeRoot.empty() ? L"文件夹" : L"文件夹  " + g_app.fileTreeRoot;
        DrawTextW(dc, text.c_str(), -1, &title, DT_SINGLELINE | DT_VCENTER | DT_PATH_ELLIPSIS | DT_NOPREFIX);
        if (g_app.fileTreeRoot.empty()) {
            RECT hint{Scale(16), Scale(kTreeHeaderHeight) + Scale(12), client.right - Scale(12), Scale(kTreeHeaderHeight) + Scale(40)};
            DrawTextW(dc, L"还没有打开文件夹", -1, &hint, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        }
        SelectObject(dc, oldFont);
        EndPaint(panel, &paint);
        return 0;
    }
    case WM_CTLCOLORBTN:
        return reinterpret_cast<LRESULT>(g_app.windowBrush);
    case WM_COMMAND:
        if (LOWORD(wParam) == kTreeOpenButton) { FileTreeChooseFolder(); return 0; }
        break;
    case WM_TIMER:
        if (wParam == 1) {
            KillTimer(panel, 1);
            // Not while a name is being edited: the rebuild would throw the edit away.
            if (TreeView_GetEditControl(g_fileTree.tree)) SetTimer(panel, 1, 1000, nullptr);
            else FileTreeRefresh();
            return 0;
        }
        break;
    case kMessageTreeChanged:
        SetTimer(panel, 1, 400, nullptr);
        return 0;
    case kMessageTreeRefresh:
        FileTreeRefresh();
        if (lParam) {
            // lParam: a heap string with the path to select afterwards.
            std::unique_ptr<std::wstring> path(reinterpret_cast<std::wstring*>(lParam));
            if (HTREEITEM item = FileTreeFind(*path, true)) {
                TreeView_SelectItem(g_fileTree.tree, item);
                TreeView_EnsureVisible(g_fileTree.tree, item);
            }
        }
        return 0;
    case WM_NOTIFY: {
        const NMHDR* header = reinterpret_cast<const NMHDR*>(lParam);
        if (header->hwndFrom != g_fileTree.tree) break;
        HWND tree = g_fileTree.tree;
        switch (header->code) {
        case TVN_ITEMEXPANDINGW: {
            const auto* change = reinterpret_cast<const NMTREEVIEWW*>(lParam);
            if (change->action == TVE_EXPAND && change->itemNew.lParam == kTreeFolder) FileTreePopulate(change->itemNew.hItem);
            return FALSE;
        }
        case NM_DBLCLK: {
            TVHITTESTINFO hit{};
            GetCursorPos(&hit.pt);
            ScreenToClient(tree, &hit.pt);
            HTREEITEM item = TreeView_HitTest(tree, &hit);
            if (item && FileTreeItemKind(item) == kTreeFile) { FileTreeOpenItem(item); return TRUE; }
            return FALSE;
        }
        case NM_RETURN:
            if (HTREEITEM item = TreeView_GetSelection(tree)) {
                if (FileTreeItemKind(item) == kTreeFile) FileTreeOpenItem(item);
                else TreeView_Expand(tree, item, TVE_TOGGLE);
            }
            return TRUE;
        case NM_RCLICK: {
            TVHITTESTINFO hit{};
            GetCursorPos(&hit.pt);
            POINT screen = hit.pt;
            ScreenToClient(tree, &hit.pt);
            HTREEITEM item = TreeView_HitTest(tree, &hit);
            if (item) TreeView_SelectItem(tree, item);
            FileTreeContextMenu(item, screen);
            return TRUE;
        }
        case TVN_KEYDOWN: {
            const auto* key = reinterpret_cast<const NMTVKEYDOWN*>(lParam);
            HTREEITEM item = TreeView_GetSelection(tree);
            if (key->wVKey == VK_F2 && item && item != TreeView_GetRoot(tree)) TreeView_EditLabel(tree, item);
            else if (key->wVKey == VK_DELETE && item) FileTreeDelete(item);
            else if (key->wVKey == VK_F5) FileTreeRefresh();
            return 0;
        }
        case TVN_BEGINLABELEDITW: {
            const auto* info = reinterpret_cast<const NMTVDISPINFOW*>(lParam);
            return info->item.hItem == TreeView_GetRoot(tree) ? TRUE : FALSE;  // TRUE cancels
        }
        case TVN_ENDLABELEDITW: {
            const auto* info = reinterpret_cast<const NMTVDISPINFOW*>(lParam);
            if (!info->item.pszText) return FALSE;
            const std::wstring parent = fs::path(FileTreeItemPath(info->item.hItem)).parent_path().wstring();
            if (FileTreeRename(info->item.hItem, info->item.pszText)) {
                // Rebuild once the tree is done with this notification.
                PostMessageW(panel, kMessageTreeRefresh, 0, reinterpret_cast<LPARAM>(new std::wstring(parent + L"\\" + TrimCopy(info->item.pszText))));
            }
            return FALSE;
        }
        default:
            break;
        }
        break;
    }
    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            POINT point{};
            GetCursorPos(&point);
            ScreenToClient(panel, &point);
            RECT client{};
            GetClientRect(panel, &client);
            if (point.x >= client.right - Scale(4)) { SetCursor(LoadCursorW(nullptr, IDC_SIZEWE)); return TRUE; }
        }
        break;
    case WM_LBUTTONDOWN: {
        RECT client{};
        GetClientRect(panel, &client);
        if (GET_X_LPARAM(lParam) >= client.right - Scale(4)) {
            POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ClientToScreen(panel, &point);
            g_fileTree.dragging = true;
            g_fileTree.dragStartX = point.x;
            g_fileTree.dragStartWidth = Scale(g_app.fileTreeWidth);
            SetCapture(panel);
            return 0;
        }
        break;
    }
    case WM_MOUSEMOVE:
        if (g_fileTree.dragging) {
            POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ClientToScreen(panel, &point);
            const int pixels = std::clamp(g_fileTree.dragStartWidth + (static_cast<int>(point.x) - g_fileTree.dragStartX), Scale(140), Scale(700));
            g_app.fileTreeWidth = MulDiv(pixels, 96, static_cast<int>(g_app.dpi));
            LayoutChildren(g_app.window);
            return 0;
        }
        break;
    case WM_LBUTTONUP:
        if (g_fileTree.dragging) {
            g_fileTree.dragging = false;
            ReleaseCapture();
            g_app.stateDirty = true;
            return 0;
        }
        break;
    case WM_DESTROY:
        FileTreeStopWatching();
        g_fileTree.tree = nullptr;
        break;
    default:
        break;
    }
    return DefWindowProcW(panel, message, wParam, lParam);
}

void ShowFileTree(bool show) {
    if (show && !g_app.fileTreePanel) {
        static bool registered = false;
        if (!registered) {
            WNDCLASSW klass{};
            klass.hInstance = g_app.instance;
            klass.lpfnWndProc = Guarded<FileTreePanelProc>;
            klass.lpszClassName = L"MCFileTree";
            klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            registered = RegisterClassW(&klass) != 0;
        }
        g_app.fileTreePanel = CreateWindowExW(WS_EX_CONTROLPARENT, L"MCFileTree", nullptr, WS_CHILD | WS_CLIPCHILDREN,
            0, 0, 0, 0, g_app.window, nullptr, g_app.instance, nullptr);
        if (!g_app.fileTreePanel) return;
        FileTreeApplyTheme();
        FileTreeRefresh();
    }
    if (g_app.fileTreeVisible != show) g_app.stateDirty = true;
    g_app.fileTreeVisible = show;
    if (g_app.fileTreePanel) ShowWindow(g_app.fileTreePanel, show ? SW_SHOW : SW_HIDE);
    FileTreeWatch();
    LayoutChildren(g_app.window);
    if (show) FileTreeRevealActive();
    else if (TabDocument* document = ActiveDocument()) SetFocus(document->editor);
    SetMenuState();
}
