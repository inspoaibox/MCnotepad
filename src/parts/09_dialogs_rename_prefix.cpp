// ===========================================================================
// Input dialog, tab rename, text tools and Chinese -> pinyin.
// ===========================================================================

// ---- Small modal input dialog (1-2 text fields) ------------------------------

struct PromptChoice {
    std::wstring label;
    std::vector<std::wstring> options;
    int selected = 0;
};

// ---- Common regular expressions and a short regex guide ------------------------

// Groups are non-capturing unless the group is the value: custom extraction
// takes the first capture group.
struct RegexPreset { const wchar_t* name; const wchar_t* pattern; };
const RegexPreset kRegexPresets[] = {
    {L"网址链接", LR"(https?://[^\s"'<>]+)"},
    {L"邮箱地址", LR"([\w.%+-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,})"},
    {L"手机号（中国大陆）", LR"((?<!\d)1[3-9]\d{9}(?!\d))"},
    {L"IPv4 地址", LR"(\b(?:(?:25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)\.){3}(?:25[0-5]|2[0-4]\d|1\d\d|[1-9]?\d)\b)"},
    {L"日期（2024-01-05、2024/1/5）", LR"(\d{4}[-/.](?:0?[1-9]|1[0-2])[-/.](?:0?[1-9]|[12]\d|3[01]))"},
    {L"数字（含负数、小数）", LR"(-?\d+(?:\.\d+)?)"},
    {L"连续的汉字", LR"([\u4e00-\u9fa5]+)"},
    {L"dp/ 后面的编号（亚马逊 ASIN）", LR"((?<=dp/)[A-Z0-9]{10})"},
    {L"网址参数 id= 的值（id 可改成别的名字）", LR"((?<=[?&]id=)[^&#\s]+)"},
    {L"双引号里的内容（第 1 组）", LR"re("([^"\r\n]*)")re"},
    {L"方括号里的内容（第 1 组）", LR"(\[([^\]\r\n]*)\])"},
    {L"HTML 标签", LR"(<[^>]+>)"},
    {L"行尾空格（替换为空即可删除）", LR"([ \t]+$)"},
};

const wchar_t kRegexHelpText[] =
    L"正则表达式速查\r\n"
    L"\r\n"
    L"【字符】\r\n"
    L"  .\t任意一个字符（不含换行）；要跨行用 [\\s\\S]\r\n"
    L"  \\d   \\D\t数字 / 非数字\r\n"
    L"  \\w   \\W\t字母、数字、下划线 / 其他\r\n"
    L"  \\s   \\S\t空白（空格、制表符、换行） / 非空白\r\n"
    L"  [abc]\ta、b、c 中的一个；[a-z0-9] 表示范围\r\n"
    L"  [^abc]\t除 a、b、c 以外的一个字符\r\n"
    L"  [\\u4e00-\\u9fa5]\t一个汉字\r\n"
    L"\r\n"
    L"【次数】写在字符或分组后面\r\n"
    L"  *\t0 次或多次\r\n"
    L"  +\t1 次或多次\r\n"
    L"  ?\t0 次或 1 次（可有可无）\r\n"
    L"  {3}\t正好 3 次\r\n"
    L"  {2,5}   {2,}\t2 到 5 次 / 至少 2 次\r\n"
    L"  *?   +?\t尽量少地匹配，如 <.+?> 只匹配一个标签\r\n"
    L"\r\n"
    L"【位置】不占字符\r\n"
    L"  ^   $\t行首 / 行尾\r\n"
    L"  \\b\t单词边界，如 \\bcat\\b 不匹配 category\r\n"
    L"  (?=abc)\t后面紧跟 abc\r\n"
    L"  (?!abc)\t后面不是 abc\r\n"
    L"  (?<=abc)\t前面是 abc（只能写在表达式最前面）\r\n"
    L"  (?<!abc)\t前面不是 abc（只能写在表达式最前面）\r\n"
    L"\r\n"
    L"【分组】\r\n"
    L"  (abc)\t捕获分组：替换时用 $1、$2 引用，$& 表示整个匹配\r\n"
    L"  (?:abc)\t只分组、不捕获\r\n"
    L"  a|b\ta 或 b，如 \\.(?:jpg|png)\r\n"
    L"\r\n"
    L"【转义】\r\n"
    L"  \\.  \\(  \\$\t. * + ? ( ) [ ] { } ^ $ | \\ 要匹配它本身时，前面加 \\\r\n"
    L"\r\n"
    L"【例子】\r\n"
    L"dp/ 后面的编号\r\n"
    L"  \t(?<=dp/)[^/?]+\r\n"
    L"等号后面的值（id=123 取 123）\r\n"
    L"  \t(?<=id=)[^&\\s]+\r\n"
    L"双引号里的内容（提取时取第 1 组）\r\n"
    L"  \t\"([^\"]*)\"\r\n"
    L"不以 .tmp 结尾的行\r\n"
    L"  \t^(?!.*\\.tmp$).+$\r\n"
    L"日期 2024-01-05 改成 2024/01/05\r\n"
    L"  查找\t(\\d{4})-(\\d{2})-(\\d{2})\r\n"
    L"  替换为\t$1/$2/$3\r\n"
    L"“姓名,电话”两列互换\r\n"
    L"  查找\t^([^,]*),(.*)$\r\n"
    L"  替换为\t$2,$1\r\n"
    L"删除行尾空格\r\n"
    L"  查找\t[ \\t]+$\r\n"
    L"  替换为\t（留空）\r\n"
    L"\r\n"
    L"【在 MCnotepad 中】\r\n"
    L"· 提取数据 → 自定义正则：有捕获组时只提取第 1 组，否则提取整个匹配\r\n"
    L"· 替换内容里 \\n 表示换行，\\t 表示制表符\r\n"
    L"· ^ 和 $ 匹配每一行的开头和结尾\r\n"
    L"· 大小写由“区分大小写”选项控制\r\n"
    L"· 不支持：命名分组 (?<名字>…)、内联选项 (?i)、原子分组 (?>…)、\\p{…}\r\n"
    L"· 对话框里的“常用正则”可以直接填入现成的表达式\r\n";

HWND g_regexHelp = nullptr;

LRESULT CALLBACK RegexHelpProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE: {
        HWND text = CreateWindowExW(0, L"EDIT", kRegexHelpText,
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
            0, 0, 0, 0, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(1)), g_app.instance, nullptr);
        SendMessageW(text, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
        SendMessageW(text, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(Scale(10), Scale(10)));
        // Rows are "  code<TAB>description": one stop for the description column.
        int stop = 76;  // dialog units
        SendMessageW(text, EM_SETTABSTOPS, 1, reinterpret_cast<LPARAM>(&stop));
        if (g_app.darkTheme) SetWindowTheme(text, L"DarkMode_Explorer", nullptr);
        return 0;
    }
    case WM_SIZE:
        MoveWindow(GetDlgItem(window, 1), 0, Scale(6), LOWORD(lParam), std::max(0, HIWORD(lParam) - Scale(6)), TRUE);
        return 0;
    case WM_ERASEBKGND: {
        RECT client{};
        GetClientRect(window, &client);
        FillRect(reinterpret_cast<HDC>(wParam), &client, g_app.controlBrush);
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, CurrentPalette().controlText);
        SetBkColor(dc, CurrentPalette().controlBackground);
        return reinterpret_cast<LRESULT>(g_app.controlBrush);
    }
    case WM_DESTROY:
        if (g_regexHelp == window) g_regexHelp = nullptr;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

// Esc closes the guide.
LRESULT CALLBACK RegexHelpTextProc(HWND text, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (message == WM_KEYDOWN && wParam == VK_ESCAPE) { DestroyWindow(GetParent(text)); return 0; }
    if (message == WM_GETDLGCODE) return DefSubclassProc(text, message, wParam, lParam) & ~DLGC_HASSETSEL;
    return DefSubclassProc(text, message, wParam, lParam);
}

// A window of its own next to `owner`, so the pattern can be typed while reading.
void ShowRegexHelp(HWND owner) {
    if (g_regexHelp && IsWindow(g_regexHelp)) {
        ShowWindow(g_regexHelp, SW_SHOWNORMAL);
        SetForegroundWindow(g_regexHelp);
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSW klass{};
        klass.hInstance = g_app.instance;
        klass.lpfnWndProc = Guarded<RegexHelpProc>;
        klass.lpszClassName = L"MCnotepadRegexHelp";
        klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        klass.hIcon = LoadIconW(g_app.instance, MAKEINTRESOURCEW(1));
        registered = RegisterClassW(&klass) != 0;
    }
    RECT anchor{};
    GetWindowRect(owner ? owner : g_app.window, &anchor);
    const int width = Scale(560), height = Scale(640);
    HMONITOR monitor = MonitorFromWindow(owner ? owner : g_app.window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{sizeof(info)};
    GetMonitorInfoW(monitor, &info);
    // To the right of the dialog when there is room, else to its left.
    int x = anchor.right + Scale(8);
    if (x + width > info.rcWork.right) x = std::max<int>(info.rcWork.left, anchor.left - width - Scale(8));
    const int y = std::clamp<int>(anchor.top, info.rcWork.top, std::max<int>(info.rcWork.top, info.rcWork.bottom - height));
    g_regexHelp = CreateWindowExW(0, L"MCnotepadRegexHelp", L"正则表达式速查", WS_OVERLAPPEDWINDOW,
        x, y, width, height, owner ? owner : g_app.window, nullptr, g_app.instance, nullptr);
    if (!g_regexHelp) return;
    ApplyWindowFrameTheme(g_regexHelp);
    HWND text = GetDlgItem(g_regexHelp, 1);
    SetWindowSubclass(text, RegexHelpTextProc, 1, 0);
    ShowWindow(g_regexHelp, SW_SHOW);
    SetFocus(text);
    SendMessageW(text, EM_SETSEL, 0, 0);
}

constexpr int kPromptRegexPresets = 3001;
constexpr int kPromptRegexHelp = 3002;

struct PromptState {
    int regexField = -1;  // the field that holds a regex: preset and help buttons
    std::vector<PromptChoice>* choices = nullptr;
    std::vector<HWND> combos;
    std::vector<std::wstring> labels;
    std::vector<std::wstring>* values = nullptr;
    std::vector<HWND> edits;
    std::vector<std::pair<std::wstring, bool>>* checks = nullptr;
    std::vector<HWND> checkboxes;
    bool done = false;
    bool accepted = false;
};

LRESULT CALLBACK PromptProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<PromptState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
    case WM_CREATE: {
        state = static_cast<PromptState*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        int y = 16;
        for (size_t i = 0; i < state->labels.size(); ++i) {
            HWND label = CreateWindowExW(0, L"STATIC", state->labels[i].c_str(), WS_CHILD | WS_VISIBLE,
                Scale(16), Scale(y), Scale(340), Scale(20), window, nullptr, g_app.instance, nullptr);
            HWND edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", (*state->values)[i].c_str(),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                Scale(16), Scale(y + 22), Scale(340), Scale(26), window, nullptr, g_app.instance, nullptr);
            for (HWND control : {label, edit}) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
            state->edits.push_back(edit);
            y += 58;
        }
        if (state->choices) {
            for (const PromptChoice& choice : *state->choices) {
                HWND label = CreateWindowExW(0, L"STATIC", choice.label.c_str(), WS_CHILD | WS_VISIBLE,
                    Scale(16), Scale(y), Scale(340), Scale(20), window, nullptr, g_app.instance, nullptr);
                HWND combo = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                    Scale(16), Scale(y + 22), Scale(340), Scale(200), window, nullptr, g_app.instance, nullptr);
                for (const std::wstring& option : choice.options) SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(option.c_str()));
                SendMessageW(combo, CB_SETCURSEL, std::clamp(choice.selected, 0, static_cast<int>(choice.options.size()) - 1), 0);
                for (HWND control : {label, combo}) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
                if (g_app.darkTheme) SetWindowTheme(combo, L"DarkMode_CFD", nullptr);
                state->combos.push_back(combo);
                y += 58;
            }
        }
        if (state->checks) {
            for (const auto& [text, checked] : *state->checks) {
                HWND box = CreateWindowExW(0, L"BUTTON", text.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                    Scale(16), Scale(y), Scale(340), Scale(24), window, nullptr, g_app.instance, nullptr);
                SendMessageW(box, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
                SendMessageW(box, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
                ThemeCheckbox(box);
                state->checkboxes.push_back(box);
                y += 28;
            }
        }
        if (state->regexField >= 0 && state->regexField < static_cast<int>(state->edits.size())) {
            HWND presets = CreateWindowExW(0, L"BUTTON", L"常用正则 ▾", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                Scale(16), Scale(y + 4), Scale(82), Scale(28), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kPromptRegexPresets)), g_app.instance, nullptr);
            HWND help = CreateWindowExW(0, L"BUTTON", L"正则帮助", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                Scale(102), Scale(y + 4), Scale(74), Scale(28), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kPromptRegexHelp)), g_app.instance, nullptr);
            for (HWND control : {presets, help}) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
            ThemePushButtons({presets, help});
        }
        HWND ok = CreateWindowExW(0, L"BUTTON", L"确定", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            Scale(186), Scale(y + 4), Scale(82), Scale(28), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), g_app.instance, nullptr);
        HWND cancel = CreateWindowExW(0, L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            Scale(274), Scale(y + 4), Scale(82), Scale(28), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), g_app.instance, nullptr);
        for (HWND control : {ok, cancel}) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
        return 0;
    }
    case WM_COMMAND:
        if (state && LOWORD(wParam) == kPromptRegexHelp) { ShowRegexHelp(window); return 0; }
        if (state && LOWORD(wParam) == kPromptRegexPresets && state->regexField >= 0) {
            HMENU menu = CreatePopupMenu();
            int id = 1;
            for (const RegexPreset& preset : kRegexPresets) {
                AppendMenuW(menu, MF_STRING, static_cast<UINT_PTR>(id++), (std::wstring(preset.name) + L"\t" + preset.pattern).c_str());
            }
            RECT button{};
            GetWindowRect(reinterpret_cast<HWND>(lParam), &button);
            const int chosen = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, button.left, button.bottom, window, nullptr);
            DestroyMenu(menu);
            if (chosen > 0) {
                HWND field = state->edits[static_cast<size_t>(state->regexField)];
                SetWindowTextW(field, kRegexPresets[chosen - 1].pattern);
                SetFocus(field);
                SendMessageW(field, EM_SETSEL, 0, -1);
            }
            return 0;
        }
        if (state && (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)) {
            if (LOWORD(wParam) == IDOK) {
                for (size_t i = 0; i < state->edits.size(); ++i) (*state->values)[i] = GetWindowTextValue(state->edits[i]);
                for (size_t i = 0; i < state->checkboxes.size(); ++i) {
                    (*state->checks)[i].second = SendMessageW(state->checkboxes[i], BM_GETCHECK, 0, 0) == BST_CHECKED;
                }
                for (size_t i = 0; i < state->combos.size(); ++i) {
                    (*state->choices)[i].selected = static_cast<int>(SendMessageW(state->combos[i], CB_GETCURSEL, 0, 0));
                }
                state->accepted = true;
            }
            state->done = true;
            return 0;
        }
        break;
    case WM_CLOSE:
        if (state) state->done = true;
        return 0;
    case WM_ERASEBKGND: {
        RECT client{};
        GetClientRect(window, &client);
        FillRect(reinterpret_cast<HDC>(wParam), &client, g_app.windowBrush);
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, CurrentPalette().controlText);
        SetBkColor(dc, CurrentPalette().windowBackground);
        return reinterpret_cast<LRESULT>(g_app.windowBrush);
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, CurrentPalette().controlText);
        SetBkColor(dc, CurrentPalette().controlBackground);
        return reinterpret_cast<LRESULT>(g_app.controlBrush);
    }
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

// Shows a modal dialog; returns false if cancelled. `values` holds the initial
// text of each field and receives the result.
void ThemeCheckbox(HWND box) {
    if (g_app.darkTheme) SetWindowTheme(box, L"", L"");
}

void ThemePushButtons(std::initializer_list<HWND> buttons) {
    for (HWND button : buttons) {
        if (button && g_app.darkTheme) SetWindowTheme(button, L"DarkMode_Explorer", nullptr);
    }
}

bool PromptForText(const wchar_t* title, const std::vector<std::wstring>& labels, std::vector<std::wstring>& values,
    std::vector<std::pair<std::wstring, bool>>* checks, std::vector<PromptChoice>* choices, int regexField) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSW klass{};
        klass.hInstance = g_app.instance;
        klass.lpfnWndProc = Guarded<PromptProc>;
        klass.lpszClassName = L"MCnotepadPrompt";
        klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        registered = RegisterClassW(&klass) != 0;
    }
    values.resize(labels.size());
    PromptState state;
    state.labels = labels;
    state.values = &values;
    state.checks = checks;
    state.choices = choices;
    state.regexField = regexField;
    RECT owner{};
    GetWindowRect(g_app.window, &owner);
    const int checkHeight = checks ? 28 * static_cast<int>(checks->size()) : 0;
    const int choiceHeight = choices ? 58 * static_cast<int>(choices->size()) : 0;
    RECT frame{0, 0, Scale(372), Scale(16 + 58 * static_cast<int>(labels.size()) + choiceHeight + checkHeight + 48)};
    AdjustWindowRectExForDpi(&frame, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME, g_app.dpi);
    const int width = frame.right - frame.left;
    const int height = frame.bottom - frame.top;
    HWND dialog = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"MCnotepadPrompt", title,
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        owner.left + (owner.right - owner.left - width) / 2, owner.top + Scale(120), width, height,
        g_app.window, nullptr, g_app.instance, &state);
    if (!dialog) return false;
    ApplyWindowFrameTheme(dialog);
    EnableWindow(g_app.window, FALSE);
    ShowWindow(dialog, SW_SHOW);
    if (!state.edits.empty()) {
        SetFocus(state.edits[0]);
        SendMessageW(state.edits[0], EM_SETSEL, 0, -1);
    } else if (!state.combos.empty()) {
        SetFocus(state.combos[0]);
    }
    MSG message{};
    ModalScope modalScope;
    while (!state.done && GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(dialog, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (message.message == WM_QUIT) PostQuitMessage(static_cast<int>(message.wParam));
    EnableWindow(g_app.window, TRUE);
    DestroyWindow(dialog);
    SetForegroundWindow(g_app.window);
    if (TabDocument* document = ActiveDocument()) SetFocus(document->editor);
    return state.accepted;
}

// ---- Transient status-bar notice ------------------------------------------------

void ShowNotice(const std::wstring& text) {
    g_app.statusNotice = text;
    g_app.statusNoticeUntil = GetTickCount64() + 4000;
    UpdateStatusBar();
}

// ---- Tab rename -----------------------------------------------------------------

std::wstring TrimCopy(std::wstring_view text) {
    const size_t first = text.find_first_not_of(L" \t　");
    if (first == std::wstring_view::npos) return {};
    const size_t last = text.find_last_not_of(L" \t　");
    return std::wstring(text.substr(first, last - first + 1));
}

// Untitled tabs just get a new label (used as the suggested name when saving).
// Saved files are renamed on disk, in the same folder.
void RenameDocument(int index) {
    if (index < 0 || index >= static_cast<int>(g_app.documents.size())) return;
    const bool onDisk = !g_app.documents[static_cast<size_t>(index)].untitled &&
        !g_app.documents[static_cast<size_t>(index)].path.empty();
    std::vector<std::wstring> values{g_app.documents[static_cast<size_t>(index)].title};
    if (!PromptForText(onDisk ? L"重命名文件" : L"重命名标签",
            {onDisk ? L"新文件名（文件会在原文件夹中改名）：" : L"标签名称："}, values)) {
        return;
    }
    TabDocument& document = g_app.documents[static_cast<size_t>(index)];
    const std::wstring name = TrimCopy(values[0]);
    if (name.empty() || name == document.title) return;
    if (name.find_first_of(L"\\/:*?\"<>|") != std::wstring::npos) {
        MessageBoxW(g_app.window, L"名称不能包含以下字符：\\ / : * ? \" < > |", kWindowTitle, MB_ICONWARNING);
        return;
    }
    if (!onDisk) {
        document.title = name;
    } else {
        const fs::path source = document.path;
        const fs::path target = source.parent_path() / name;
        std::error_code error;
        // A case-only rename (readme.md -> README.md) targets the same file.
        if (fs::exists(target, error) && !SamePath(source, target)) {
            MessageBoxW(g_app.window, (L"同一文件夹中已有名为“" + name + L"”的文件。").c_str(), kWindowTitle, MB_ICONWARNING);
            return;
        }
        if (!MoveFileExW(source.c_str(), target.c_str(), 0)) {
            const DWORD code = GetLastError();
            const std::wstring reason = code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND
                ? L"原文件已不存在，可以用“另存为”保存到新位置。"
                : code == ERROR_SHARING_VIOLATION || code == ERROR_ACCESS_DENIED
                ? L"文件正被其他程序使用，或没有修改权限。"
                : L"错误代码 " + std::to_wstring(code) + L"。";
            MessageBoxW(g_app.window, (L"重命名失败：" + reason).c_str(), kWindowTitle, MB_ICONWARNING);
            return;
        }
        document.path = target.wstring();
        document.title = FileTitle(target);
        document.fileTimestamp = FileTimestamp(target);
        if (document.language == kLanguageAuto) HighlightDocument(document);
    }
    UpdateTabTitle(index);
    UpdateStatusBar();
    g_app.stateDirty = true;
    PersistAll(false);
    ShowNotice(L"已重命名为 " + document.title);
}

// ---- Prefix/suffix batch processor -------------------------------------------

enum class PrefixSuffixOperation { Add = 0, Remove = 1, Replace = 2, FixedDelete = 3 };
enum class PrefixSuffixTarget { Prefix = 0, Suffix = 1, Both = 2 };
enum class PrefixSuffixScope { Selection = 0, CurrentDocument = 1, AllDocuments = 2 };

struct PrefixSuffixRule {
    PrefixSuffixOperation operation = PrefixSuffixOperation::Add;
    PrefixSuffixTarget target = PrefixSuffixTarget::Prefix;
    PrefixSuffixScope scope = PrefixSuffixScope::Selection;
    std::wstring prefix;
    std::wstring suffix;
    std::wstring replacement;
    int fixedLength = 1;
    bool regex = false;
    bool matchCase = false;
    bool skipBlank = true;
    bool skipExisting = true;
    bool trimWhitespace = true;
};

struct PrefixSuffixResult {
    std::wstring text;
    int totalLines = 0;
    int changedLines = 0;
    int skippedLines = 0;
};

constexpr size_t kPrefixSuffixHistoryLimit = 100;
std::vector<PrefixSuffixRule> g_recentPrefixSuffixRules;
bool g_prefixSuffixHistoryLoaded = false;
void SavePrefixSuffixHistory();

bool PrefixSuffixEqual(std::wstring_view a, std::wstring_view b, bool matchCase) {
    if (a.size() != b.size()) return false;
    if (matchCase) return a == b;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::towlower(a[i]) != std::towlower(b[i])) return false;
    }
    return true;
}

struct PrefixSuffixMatch {
    bool found = false;
    size_t start = 0;
    size_t length = 0;
};

bool PrefixSuffixRegexSearch(std::wstring_view line, std::wstring_view pattern, bool matchCase,
    bool prefix, PrefixSuffixMatch& result, std::wstring& error) {
    try {
        const auto flags = std::regex_constants::ECMAScript |
            (matchCase ? std::regex_constants::syntax_option_type{} : std::regex_constants::icase);
        // Suffixes are anchored at the end of the line, so "\d+" on "a1b2"
        // finds the trailing "2" rather than giving up on the first "1".
        const std::wstring source(pattern);
        // The live preview calls this for every line: compile once per pattern.
        static std::wstring cachedSource;
        static std::regex_constants::syntax_option_type cachedFlags{};
        static bool cachedPrefix = false;
        static std::unique_ptr<UserRegex> cached;
        if (!cached || cachedSource != source || cachedFlags != flags || cachedPrefix != prefix) {
            cached.reset();
            cached = prefix ? std::make_unique<UserRegex>(source, flags) : std::make_unique<UserRegex>(source, flags, L"(?:", L")$");
            cachedSource = source;
            cachedFlags = flags;
            cachedPrefix = prefix;
        }
        const UserRegex& expression = *cached;
        const std::wstring value(line);
        std::wsmatch match;
        if (!expression.Search(value, match, prefix ? std::regex_constants::match_continuous : std::regex_constants::match_default)) return true;
        result = {true, static_cast<size_t>(match[0].first - value.cbegin()), static_cast<size_t>(match.length())};
        return true;
    } catch (const std::regex_error& ex) {
        error = L"正则表达式无效：" + RegexErrorText(ex) + L"。";
        return false;
    }
}

bool PrefixSuffixFind(std::wstring_view line, std::wstring_view pattern, bool regex, bool matchCase,
    bool prefix, size_t searchStart, size_t searchEnd, PrefixSuffixMatch& result, std::wstring& error) {
    if (pattern.empty()) return true;
    const std::wstring_view part = line.substr(searchStart, searchEnd - searchStart);
    if (regex) {
        PrefixSuffixMatch local;
        if (!PrefixSuffixRegexSearch(part, pattern, matchCase, prefix, local, error)) return false;
        if (local.found) result = {true, searchStart + local.start, local.length};
        return true;
    }
    if (prefix) {
        if (part.size() >= pattern.size() && PrefixSuffixEqual(part.substr(0, pattern.size()), pattern, matchCase)) {
            result = {true, searchStart, pattern.size()};
        }
    } else if (part.size() >= pattern.size() &&
               PrefixSuffixEqual(part.substr(part.size() - pattern.size()), pattern, matchCase)) {
        result = {true, searchEnd - pattern.size(), pattern.size()};
    }
    return true;
}

bool PrefixSuffixApplyLine(const PrefixSuffixRule& rule, std::wstring& line, bool& changed, std::wstring& error) {
    changed = false;
    const size_t contentStart = rule.trimWhitespace ? line.find_first_not_of(L" \t\u3000") : 0;
    const size_t contentEnd = rule.trimWhitespace ? line.find_last_not_of(L" \t\u3000") + 1 : line.size();
    if (contentStart == std::wstring::npos || contentStart >= contentEnd) return true;

    PrefixSuffixMatch prefixMatch, suffixMatch;
    const bool needPrefix = rule.target == PrefixSuffixTarget::Prefix || rule.target == PrefixSuffixTarget::Both;
    const bool needSuffix = rule.target == PrefixSuffixTarget::Suffix || rule.target == PrefixSuffixTarget::Both;
    if (needPrefix && !PrefixSuffixFind(line, rule.prefix, rule.regex, rule.matchCase, true,
        contentStart, contentEnd, prefixMatch, error)) return false;
    if (needSuffix && !PrefixSuffixFind(line, rule.suffix, rule.regex, rule.matchCase, false,
        contentStart, contentEnd, suffixMatch, error)) return false;

    if (rule.operation == PrefixSuffixOperation::Add && rule.skipExisting &&
        ((needPrefix && prefixMatch.found) || (needSuffix && suffixMatch.found))) return true;

    if (rule.operation == PrefixSuffixOperation::Add) {
        if (needSuffix) line.insert(contentEnd, rule.suffix);
        if (needPrefix) line.insert(contentStart, rule.prefix);
        changed = needPrefix || needSuffix;
        return true;
    }
    if (rule.operation == PrefixSuffixOperation::FixedDelete) {
        const size_t count = static_cast<size_t>(std::max(0, rule.fixedLength));
        if (count == 0) return true;
        if (needSuffix) {
            const size_t length = std::min(count, contentEnd - contentStart);
            if (length > 0) { line.erase(contentEnd - length, length); changed = true; }
        }
        if (needPrefix) {
            const size_t length = std::min(count, line.size() - contentStart);
            if (length > 0) { line.erase(contentStart, length); changed = true; }
        }
        return true;
    }

    const auto replacementText = [&](std::wstring_view pattern, size_t start, size_t length) -> std::wstring {
        if (!rule.regex) return rule.replacement;
        try {
            const auto flags = std::regex_constants::ECMAScript |
                (rule.matchCase ? std::regex_constants::syntax_option_type{} : std::regex_constants::icase);
            const UserRegex expression(std::wstring(pattern), flags);
            return expression.ReplaceMatched(line.substr(start, length), rule.replacement);
        } catch (const std::regex_error& ex) {
            error = L"正则表达式无效：" + RegexErrorText(ex) + L"。";
            return {};
        }
    };
    if (needSuffix && suffixMatch.found) {
        if (rule.operation == PrefixSuffixOperation::Remove) line.erase(suffixMatch.start, suffixMatch.length);
        else {
            const std::wstring replacement = replacementText(rule.suffix, suffixMatch.start, suffixMatch.length);
            if (!error.empty()) return false;
            line.replace(suffixMatch.start, suffixMatch.length, replacement);
        }
        changed = true;
    }
    if (needPrefix && prefixMatch.found) {
        if (rule.operation == PrefixSuffixOperation::Remove) line.erase(prefixMatch.start, prefixMatch.length);
        else {
            const std::wstring replacement = replacementText(rule.prefix, prefixMatch.start, prefixMatch.length);
            if (!error.empty()) return false;
            line.replace(prefixMatch.start, prefixMatch.length, replacement);
        }
        changed = true;
    }
    return true;
}

PrefixSuffixResult TransformPrefixSuffix(const std::wstring& text, const PrefixSuffixRule& rule, std::wstring& error) {
    PrefixSuffixResult result;
    std::vector<std::wstring> lines = SplitLines(text);
    result.totalLines = static_cast<int>(lines.size());
    for (std::wstring& line : lines) {
        if (rule.skipBlank && TrimCopy(line).empty()) { ++result.skippedLines; continue; }
        const std::wstring before = line;
        bool changed = false;
        if (!PrefixSuffixApplyLine(rule, line, changed, error)) return {};
        if (changed && line != before) ++result.changedLines;
        else ++result.skippedLines;
    }
    result.text = JoinLines(lines, L"\r");
    return result;
}

void RememberPrefixSuffixRule(const PrefixSuffixRule& rule) {
    auto same = [&](const PrefixSuffixRule& other) {
        return rule.operation == other.operation && rule.target == other.target && rule.scope == other.scope &&
            rule.prefix == other.prefix && rule.suffix == other.suffix && rule.replacement == other.replacement &&
            rule.fixedLength == other.fixedLength && rule.regex == other.regex && rule.matchCase == other.matchCase &&
            rule.skipBlank == other.skipBlank && rule.skipExisting == other.skipExisting &&
            rule.trimWhitespace == other.trimWhitespace;
    };
    std::erase_if(g_recentPrefixSuffixRules, same);
    g_recentPrefixSuffixRules.insert(g_recentPrefixSuffixRules.begin(), rule);
    if (g_recentPrefixSuffixRules.size() > kPrefixSuffixHistoryLimit) g_recentPrefixSuffixRules.resize(kPrefixSuffixHistoryLimit);
    SavePrefixSuffixHistory();
}

const wchar_t* PrefixSuffixOperationName(PrefixSuffixOperation operation) {
    switch (operation) {
    case PrefixSuffixOperation::Add: return L"添加";
    case PrefixSuffixOperation::Remove: return L"删除";
    case PrefixSuffixOperation::Replace: return L"替换";
    case PrefixSuffixOperation::FixedDelete: return L"定长删除";
    default: return L"操作";
    }
}

const wchar_t* PrefixSuffixTargetName(PrefixSuffixTarget target) {
    switch (target) {
    case PrefixSuffixTarget::Prefix: return L"前缀";
    case PrefixSuffixTarget::Suffix: return L"后缀";
    case PrefixSuffixTarget::Both: return L"前缀+后缀";
    default: return L"目标";
    }
}

std::wstring PrefixSuffixShortText(std::wstring_view value) {
    constexpr size_t kMax = 22;
    if (value.size() <= kMax) return std::wstring(value);
    return std::wstring(value.substr(0, kMax)) + L"…";
}

std::wstring PrefixSuffixRuleLabel(const PrefixSuffixRule& rule) {
    std::wstring label = std::wstring(PrefixSuffixOperationName(rule.operation)) + L" · " +
        PrefixSuffixTargetName(rule.target);
    if (!rule.prefix.empty()) label += L" · 前缀: " + PrefixSuffixShortText(rule.prefix);
    if (!rule.suffix.empty()) label += L" · 后缀: " + PrefixSuffixShortText(rule.suffix);
    if (rule.operation == PrefixSuffixOperation::Replace && !rule.replacement.empty()) {
        label += L" → " + PrefixSuffixShortText(rule.replacement);
    }
    if (rule.operation == PrefixSuffixOperation::FixedDelete) {
        label += L" · " + std::to_wstring(rule.fixedLength) + L" 字符";
    }
    return label;
}

fs::path PrefixSuffixHistoryPath() {
    return g_app.dataDirectory / L"prefix-suffix-history.dat";
}

void SavePrefixSuffixHistory() {
    std::ostringstream output;
    output << "MCPREFIXHISTORY\t1\n";
    for (const PrefixSuffixRule& rule : g_recentPrefixSuffixRules) {
        output << static_cast<int>(rule.operation) << '\t'
               << static_cast<int>(rule.target) << '\t'
               << static_cast<int>(rule.scope) << '\t'
               << rule.fixedLength << '\t'
               << (rule.regex ? 1 : 0) << '\t'
               << (rule.matchCase ? 1 : 0) << '\t'
               << (rule.skipBlank ? 1 : 0) << '\t'
               << (rule.skipExisting ? 1 : 0) << '\t'
               << (rule.trimWhitespace ? 1 : 0) << '\t'
               << HexEncode(WideToUtf8(rule.prefix)) << '\t'
               << HexEncode(WideToUtf8(rule.suffix)) << '\t'
               << HexEncode(WideToUtf8(rule.replacement)) << '\n';
    }
    WriteDataFile(PrefixSuffixHistoryPath(), output.str());
}

void LoadPrefixSuffixHistory() {
    if (g_prefixSuffixHistoryLoaded) return;
    g_prefixSuffixHistoryLoaded = true;
    std::ifstream input(PrefixSuffixHistoryPath(), std::ios::binary);
    if (!input) return;
    std::string line;
    while (std::getline(input, line) && g_recentPrefixSuffixRules.size() < kPrefixSuffixHistoryLimit) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::vector<std::string> parts = SplitTabs(line);
        if (parts.size() < 12 || parts[0] == "MCPREFIXHISTORY") continue;
        PrefixSuffixRule rule;
        int operation = 0, target = 0, scope = 0, fixedLength = 1;
        int regex = 0, matchCase = 0, skipBlank = 1, skipExisting = 1, trimWhitespace = 1;
        if (!ParseInt(parts[0], operation) || !ParseInt(parts[1], target) || !ParseInt(parts[2], scope) ||
            !ParseInt(parts[3], fixedLength) || !ParseInt(parts[4], regex) || !ParseInt(parts[5], matchCase) ||
            !ParseInt(parts[6], skipBlank) || !ParseInt(parts[7], skipExisting) || !ParseInt(parts[8], trimWhitespace)) continue;
        rule.operation = static_cast<PrefixSuffixOperation>(std::clamp(operation, 0, 3));
        rule.target = static_cast<PrefixSuffixTarget>(std::clamp(target, 0, 2));
        rule.scope = static_cast<PrefixSuffixScope>(std::clamp(scope, 0, 2));
        rule.fixedLength = std::max(0, fixedLength);
        rule.regex = regex != 0;
        rule.matchCase = matchCase != 0;
        rule.skipBlank = skipBlank != 0;
        rule.skipExisting = skipExisting != 0;
        rule.trimWhitespace = trimWhitespace != 0;
        rule.prefix = Utf8ToWide(HexDecode(parts[9]));
        rule.suffix = Utf8ToWide(HexDecode(parts[10]));
        rule.replacement = Utf8ToWide(HexDecode(parts[11]));
        g_recentPrefixSuffixRules.push_back(std::move(rule));
    }
}

struct PrefixSuffixDialogState {
    PrefixSuffixRule rule;
    HWND operation = nullptr, target = nullptr, scope = nullptr, history = nullptr;
    HWND prefix = nullptr, suffix = nullptr, replacement = nullptr, fixedLength = nullptr;
    HWND regex = nullptr, matchCase = nullptr, skipBlank = nullptr, skipExisting = nullptr, trimWhitespace = nullptr;
    HWND summary = nullptr, addHistory = nullptr, deleteHistory = nullptr;
    HWND preview = nullptr;  // the result for the current tab
    bool done = false;
    bool accepted = false;
    bool populating = false;
};

enum : int {
    kPsOperation = 50101, kPsTarget, kPsScope, kPsHistory, kPsPrefix, kPsSuffix, kPsReplacement, kPsFixedLength,
    kPsRegex, kPsMatchCase, kPsSkipBlank, kPsSkipExisting, kPsTrimWhitespace, kPsSummary, kPsAddHistory, kPsDeleteHistory,
};

void PrefixSuffixSetControlText(HWND control, const std::wstring& value) {
    SetWindowTextW(control, value.c_str());
}

void PrefixSuffixLoadControls(PrefixSuffixDialogState& state) {
    state.populating = true;
    SendMessageW(state.operation, CB_SETCURSEL, static_cast<WPARAM>(state.rule.operation), 0);
    SendMessageW(state.target, CB_SETCURSEL, static_cast<WPARAM>(state.rule.target), 0);
    SendMessageW(state.scope, CB_SETCURSEL, static_cast<WPARAM>(state.rule.scope), 0);
    PrefixSuffixSetControlText(state.prefix, state.rule.prefix);
    PrefixSuffixSetControlText(state.suffix, state.rule.suffix);
    PrefixSuffixSetControlText(state.replacement, state.rule.replacement);
    PrefixSuffixSetControlText(state.fixedLength, std::to_wstring(state.rule.fixedLength));
    SendMessageW(state.regex, BM_SETCHECK, state.rule.regex ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(state.matchCase, BM_SETCHECK, state.rule.matchCase ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(state.skipBlank, BM_SETCHECK, state.rule.skipBlank ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(state.skipExisting, BM_SETCHECK, state.rule.skipExisting ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(state.trimWhitespace, BM_SETCHECK, state.rule.trimWhitespace ? BST_CHECKED : BST_UNCHECKED, 0);
    state.populating = false;
}

void PrefixSuffixReadControls(PrefixSuffixDialogState& state) {
    state.rule.operation = static_cast<PrefixSuffixOperation>(SendMessageW(state.operation, CB_GETCURSEL, 0, 0));
    state.rule.target = static_cast<PrefixSuffixTarget>(SendMessageW(state.target, CB_GETCURSEL, 0, 0));
    state.rule.scope = static_cast<PrefixSuffixScope>(SendMessageW(state.scope, CB_GETCURSEL, 0, 0));
    state.rule.prefix = GetWindowTextValue(state.prefix);
    state.rule.suffix = GetWindowTextValue(state.suffix);
    state.rule.replacement = GetWindowTextValue(state.replacement);
    state.rule.fixedLength = std::max(0, _wtoi(GetWindowTextValue(state.fixedLength).c_str()));
    state.rule.regex = SendMessageW(state.regex, BM_GETCHECK, 0, 0) == BST_CHECKED;
    state.rule.matchCase = SendMessageW(state.matchCase, BM_GETCHECK, 0, 0) == BST_CHECKED;
    state.rule.skipBlank = SendMessageW(state.skipBlank, BM_GETCHECK, 0, 0) == BST_CHECKED;
    state.rule.skipExisting = SendMessageW(state.skipExisting, BM_GETCHECK, 0, 0) == BST_CHECKED;
    state.rule.trimWhitespace = SendMessageW(state.trimWhitespace, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void PrefixSuffixRefreshHistoryList(PrefixSuffixDialogState& state) {
    if (!state.history) return;
    SendMessageW(state.history, LB_RESETCONTENT, 0, 0);
    for (const PrefixSuffixRule& rule : g_recentPrefixSuffixRules) {
        const std::wstring label = PrefixSuffixRuleLabel(rule);
        SendMessageW(state.history, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
    }
}

bool PrefixSuffixSourceForDocument(int index, const PrefixSuffixRule& rule, CHARRANGE& range, std::wstring& text) {
    if (index < 0 || index >= static_cast<int>(g_app.documents.size())) return false;
    HWND editor = g_app.documents[static_cast<size_t>(index)].editor;
    if (rule.scope == PrefixSuffixScope::Selection && index == g_app.activeIndex) {
        bool wholeDocument = false;
        ToolRange(editor, true, range, text, wholeDocument);
        return true;
    }
    const std::wstring all = GetEditorRawText(editor);
    range = CHARRANGE{0, static_cast<LONG>(all.size())};
    if (range.cpMax > 0 && all.back() == L'\r') --range.cpMax;
    text = all.substr(0, static_cast<size_t>(range.cpMax));
    return true;
}

PrefixSuffixResult BuildPrefixSuffixPreview(const PrefixSuffixRule& rule, std::wstring& original, std::wstring& error) {
    PrefixSuffixResult aggregate;
    original.clear();
    const int active = g_app.activeIndex;
    if (active < 0 || g_app.documents.empty()) return aggregate;
    if (rule.scope == PrefixSuffixScope::AllDocuments) {
        for (int index = 0; index < static_cast<int>(g_app.documents.size()); ++index) {
            CHARRANGE range{}; std::wstring source;
            if (!PrefixSuffixSourceForDocument(index, rule, range, source)) continue;
            PrefixSuffixResult item = TransformPrefixSuffix(source, rule, error);
            if (!error.empty()) return {};
            aggregate.totalLines += item.totalLines;
            aggregate.changedLines += item.changedLines;
            aggregate.skippedLines += item.skippedLines;
            if (index == active) { original = std::move(source); aggregate.text = std::move(item.text); }
        }
    } else {
        CHARRANGE range{}; std::wstring source;
        PrefixSuffixSourceForDocument(active, rule, range, source);
        original = source;
        aggregate = TransformPrefixSuffix(source, rule, error);
    }
    return aggregate;
}

void PrefixSuffixRefreshPreview(HWND window, PrefixSuffixDialogState& state) {
    if (state.populating) return;
    PrefixSuffixReadControls(state);
    std::wstring original, error;
    const PrefixSuffixResult result = BuildPrefixSuffixPreview(state.rule, original, error);
    const std::wstring summary = error.empty()
        ? L"总行数：" + std::to_wstring(result.totalLines) + L"    修改：" + std::to_wstring(result.changedLines) +
          L"    跳过：" + std::to_wstring(result.skippedLines)
        : error;
    SetWindowTextW(state.summary, summary.c_str());
    if (state.preview) {
        std::vector<std::wstring> lines = SplitLines(error.empty() ? result.text : std::wstring());
        if (lines.size() > 500) { lines.resize(500); lines.push_back(L"……（只显示前 500 行）"); }
        SetWindowTextW(state.preview, JoinLines(lines, L"\r\n").c_str());
    }
    const bool replacement = state.rule.operation == PrefixSuffixOperation::Replace;
    const bool fixed = state.rule.operation == PrefixSuffixOperation::FixedDelete;
    EnableWindow(state.replacement, replacement);
    EnableWindow(state.fixedLength, fixed);
    EnableWindow(state.skipExisting, state.rule.operation == PrefixSuffixOperation::Add);
    (void)window;
}

void PrefixSuffixApply(PrefixSuffixDialogState& state) {
    std::wstring original, error;
    const PrefixSuffixResult preview = BuildPrefixSuffixPreview(state.rule, original, error);
    if (!error.empty()) { MessageBoxW(g_app.window, error.c_str(), kWindowTitle, MB_ICONWARNING); return; }
    if (preview.changedLines == 0) { ShowNotice(L"没有需要修改的行"); return; }
    RememberPrefixSuffixRule(state.rule);
    const int oldActive = g_app.activeIndex;
    g_app.loading = true;
    int changedDocuments = 0;
    for (int index = 0; index < static_cast<int>(g_app.documents.size()); ++index) {
        if (state.rule.scope != PrefixSuffixScope::AllDocuments && index != oldActive) continue;
        CHARRANGE range{}; std::wstring source;
        PrefixSuffixSourceForDocument(index, state.rule, range, source);
        PrefixSuffixResult item = TransformPrefixSuffix(source, state.rule, error);
        if (!error.empty()) break;
        if (item.text == source) continue;
        TabDocument& document = g_app.documents[static_cast<size_t>(index)];
        SendMessageW(document.editor, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&range));
        ReplaceEditorSelection(document.editor, item.text);
        { const std::wstring loaded = GetEditorRawText(document.editor); document.textHash = HashText(loaded); document.logicalLineCount = CountRealLines(loaded); }
        document.modified = true;
        document.syntaxStale = true;
        MarkRecoveryDirty(index);
        UpdateTabTitle(index);
        ++changedDocuments;
    }
    g_app.loading = false;
    if (!error.empty()) { MessageBoxW(g_app.window, error.c_str(), kWindowTitle, MB_ICONWARNING); return; }
    RefreshGutter();
    UpdateStatusBar();
    SetMenuState();
    ShowNotice(L"已处理 " + std::to_wstring(preview.changedLines) + L" 行（" + std::to_wstring(changedDocuments) + L" 个标签）");
}

LRESULT CALLBACK PrefixSuffixDialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<PrefixSuffixDialogState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
    case WM_CREATE: {
        state = static_cast<PrefixSuffixDialogState*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        auto label = [&](const wchar_t* text, int x, int y, int width = 150) {
            HWND control = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE, Scale(x), Scale(y), Scale(width), Scale(22), window, nullptr, g_app.instance, nullptr);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE); return control;
        };
        auto combo = [&](int id, int x, int y, int width) {
            HWND control = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                Scale(x), Scale(y), Scale(width), Scale(180), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE); if (g_app.darkTheme) SetWindowTheme(control, L"DarkMode_CFD", nullptr); return control;
        };
        auto edit = [&](int id, int x, int y, int width, DWORD style = ES_AUTOHSCROLL) {
            HWND control = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                Scale(x), Scale(y), Scale(width), Scale(26), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
            SetWindowTheme(control, g_app.darkTheme ? L"DarkMode_CFD" : L"Explorer", nullptr);
            return control;
        };
        label(L"操作类型", 16, 14); state->operation = combo(kPsOperation, 16, 36, 170);
        for (const wchar_t* item : {L"添加", L"删除", L"替换", L"定长删除"}) SendMessageW(state->operation, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item));
        label(L"处理目标", 202, 14); state->target = combo(kPsTarget, 202, 36, 170);
        for (const wchar_t* item : {L"前缀（行首）", L"后缀（行尾）", L"前缀和后缀"}) SendMessageW(state->target, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item));
        label(L"处理范围", 388, 14); state->scope = combo(kPsScope, 388, 36, 230);
        for (const wchar_t* item : {L"当前选中文本（按整行）", L"当前文档", L"所有已打开文档"}) SendMessageW(state->scope, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item));
        label(L"前缀内容", 16, 84); state->prefix = edit(kPsPrefix, 16, 106, 290);
        label(L"后缀内容", 326, 84); state->suffix = edit(kPsSuffix, 326, 106, 292);
        label(L"替换内容（替换模式）", 16, 146); state->replacement = edit(kPsReplacement, 16, 168, 290);
        label(L"定长删除数量", 326, 146); state->fixedLength = edit(kPsFixedLength, 326, 168, 120);
        const auto check = [&](int id, const wchar_t* text, int x, int y, bool checked) {
            HWND control = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                Scale(x), Scale(y), Scale(280), Scale(24), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE); SendMessageW(control, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0); ThemeCheckbox(control); return control;
        };
        state->regex = check(kPsRegex, L"使用正则表达式匹配", 16, 210, false);
        state->matchCase = check(kPsMatchCase, L"区分大小写", 206, 210, false);
        state->skipBlank = check(kPsSkipBlank, L"跳过空白行", 326, 210, true);
        state->skipExisting = check(kPsSkipExisting, L"跳过已有相同前缀/后缀", 16, 238, true);
        state->trimWhitespace = check(kPsTrimWhitespace, L"忽略行首、行尾空白进行匹配", 326, 238, true);
        label(L"执行前统计", 16, 276, 300); state->summary = CreateWindowExW(0, L"STATIC", nullptr, WS_CHILD | WS_VISIBLE,
            Scale(16), Scale(298), Scale(600), Scale(24), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kPsSummary)), g_app.instance, nullptr);
        SendMessageW(state->summary, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
        label(L"处理结果预览（当前标签）", 16, 334, 300);
        state->preview = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr,
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOHSCROLL | ES_AUTOVSCROLL,
            Scale(16), Scale(356), Scale(742), Scale(254), window, nullptr, g_app.instance, nullptr);
        SendMessageW(state->preview, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.editorFont), TRUE);
        SetWindowTheme(state->preview, g_app.darkTheme ? L"DarkMode_CFD" : L"Explorer", nullptr);
        HWND ok = CreateWindowExW(0, L"BUTTON", L"执行处理", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            Scale(566), Scale(624), Scale(92), Scale(30), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), g_app.instance, nullptr);
        HWND cancel = CreateWindowExW(0, L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            Scale(666), Scale(624), Scale(92), Scale(30), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), g_app.instance, nullptr);
        ThemePushButtons({ok, cancel}); SendMessageW(ok, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE); SendMessageW(cancel, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
        label(L"历史操作（最近100条）", 790, 14, 230);
        state->history = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", nullptr,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
            Scale(790), Scale(36), Scale(320), Scale(574), window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kPsHistory)), g_app.instance, nullptr);
        SendMessageW(state->history, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
        SetWindowTheme(state->history, g_app.darkTheme ? L"DarkMode_Explorer" : L"Explorer", nullptr);
        state->addHistory = CreateWindowExW(0, L"BUTTON", L"添加记录", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            Scale(790), Scale(624), Scale(150), Scale(30), window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kPsAddHistory)), g_app.instance, nullptr);
        state->deleteHistory = CreateWindowExW(0, L"BUTTON", L"删除记录", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            Scale(960), Scale(624), Scale(150), Scale(30), window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kPsDeleteHistory)), g_app.instance, nullptr);
        ThemePushButtons({state->addHistory, state->deleteHistory});
        SendMessageW(state->addHistory, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
        SendMessageW(state->deleteHistory, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiFont), TRUE);
        PrefixSuffixRefreshHistoryList(*state);
        PrefixSuffixLoadControls(*state);
        SetTimer(window, 1, 120, nullptr);
        return 0;
    }
    case WM_TIMER:
        if (wParam == 1) { KillTimer(window, 1); PrefixSuffixRefreshPreview(window, *state); return 0; }
        break;
    case WM_COMMAND:
        if (!state) break;
        if (LOWORD(wParam) == IDOK) { PrefixSuffixReadControls(*state); state->accepted = true; state->done = true; return 0; }
        if (LOWORD(wParam) == IDCANCEL) { state->done = true; return 0; }
        if (LOWORD(wParam) == kPsHistory && HIWORD(wParam) == LBN_SELCHANGE) {
            const int selected = static_cast<int>(SendMessageW(state->history, LB_GETCURSEL, 0, 0));
            if (selected >= 0 && selected < static_cast<int>(g_recentPrefixSuffixRules.size())) {
                state->rule = g_recentPrefixSuffixRules[static_cast<size_t>(selected)];
                PrefixSuffixLoadControls(*state);
                PrefixSuffixRefreshPreview(window, *state);
            }
            return 0;
        }
        if (LOWORD(wParam) == kPsAddHistory && HIWORD(wParam) == BN_CLICKED) {
            PrefixSuffixReadControls(*state);
            RememberPrefixSuffixRule(state->rule);
            PrefixSuffixRefreshHistoryList(*state);
            SendMessageW(state->history, LB_SETCURSEL, 0, 0);
            return 0;
        }
        if (LOWORD(wParam) == kPsDeleteHistory && HIWORD(wParam) == BN_CLICKED) {
            const int selected = static_cast<int>(SendMessageW(state->history, LB_GETCURSEL, 0, 0));
            if (selected >= 0 && selected < static_cast<int>(g_recentPrefixSuffixRules.size())) {
                g_recentPrefixSuffixRules.erase(g_recentPrefixSuffixRules.begin() + selected);
                SavePrefixSuffixHistory();
                PrefixSuffixRefreshHistoryList(*state);
            }
            return 0;
        }
        if (HIWORD(wParam) == CBN_SELCHANGE || HIWORD(wParam) == EN_CHANGE || HIWORD(wParam) == BN_CLICKED) SetTimer(window, 1, 120, nullptr);
        return 0;
    case WM_CLOSE:
        if (state) state->done = true;
        return 0;
    case WM_ERASEBKGND: {
        RECT client{}; GetClientRect(window, &client); FillRect(reinterpret_cast<HDC>(wParam), &client, g_app.windowBrush); return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        const ThemePalette& palette = CurrentPalette();
        const HWND control = reinterpret_cast<HWND>(lParam);
        const bool panelText = control == state->summary;
        const bool box = message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX || control == state->preview;
        SetTextColor(dc, panelText ? palette.statusText : palette.controlText);
        SetBkColor(dc, box ? palette.controlBackground : palette.windowBackground);
        return reinterpret_cast<LRESULT>(box ? g_app.controlBrush : g_app.windowBrush);
    }
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void OpenPrefixSuffixDialog() {
    if (!ActiveDocument()) return;
    static bool registered = false;
    if (!registered) {
        WNDCLASSW klass{}; klass.hInstance = g_app.instance; klass.lpfnWndProc = Guarded<PrefixSuffixDialogProc>; klass.lpszClassName = L"MCnotepadPrefixSuffix"; klass.hCursor = LoadCursorW(nullptr, IDC_ARROW); registered = RegisterClassW(&klass) != 0;
    }
    PrefixSuffixDialogState state;
    RECT owner{}; GetWindowRect(g_app.window, &owner);
    LoadPrefixSuffixHistory();
    // Start from the last rule used (its scope follows the current selection).
    if (!g_recentPrefixSuffixRules.empty()) {
        state.rule = g_recentPrefixSuffixRules.front();
        CHARRANGE selection{};
        SendMessageW(ActiveDocument()->editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
        if (state.rule.scope == PrefixSuffixScope::Selection && selection.cpMin == selection.cpMax) state.rule.scope = PrefixSuffixScope::CurrentDocument;
    }
    RECT frame{0, 0, Scale(1140), Scale(670)}; AdjustWindowRectExForDpi(&frame, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME, g_app.dpi);
    const int width = frame.right - frame.left, height = frame.bottom - frame.top;
    HWND dialog = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"MCnotepadPrefixSuffix", L"批量处理：前缀与后缀",
        WS_POPUP | WS_CAPTION | WS_SYSMENU, owner.left + (owner.right - owner.left - width) / 2,
        owner.top + (owner.bottom - owner.top - height) / 2, width, height, g_app.window, nullptr, g_app.instance, &state);
    if (!dialog) return;
    ApplyWindowFrameTheme(dialog); EnableWindow(g_app.window, FALSE); ShowWindow(dialog, SW_SHOW); PrefixSuffixRefreshPreview(dialog, state);
    MSG message{};
    ModalScope modalScope;
    while (!state.done && GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(dialog, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
    }
    if (message.message == WM_QUIT) PostQuitMessage(static_cast<int>(message.wParam));
    EnableWindow(g_app.window, TRUE); DestroyWindow(dialog); SetForegroundWindow(g_app.window);
    if (state.accepted) PrefixSuffixApply(state);
    if (TabDocument* document = ActiveDocument()) SetFocus(document->editor);
}

// ---- Batch line deletion ------------------------------------------------------------------
// Deletes whole lines by position (before / after line N, a range, a list,
// first / last N, every N-th, odd / even), by content (containing a keyword
// or not, blank, duplicates), or part of every line (the first / last N
// characters, before / after a keyword). Line numbers count from the first
// line of what is processed (the selection's first line when it is the scope).

enum BatchDeleteMode : int {
    kBdBefore, kBdAfter, kBdRange, kBdList, kBdFirst, kBdLast, kBdEveryNth, kBdOdd, kBdEven,
    kBdContains, kBdNotContains, kBdBlank, kBdDuplicate,
    kBdCharsFirst, kBdCharsKeep, kBdCharsLast, kBdBeforeText, kBdAfterText, kBdModeCount
};

const wchar_t* const kBatchDeleteModeNames[kBdModeCount] = {
    L"删除第 N 行之前的所有行", L"删除第 N 行之后的所有行", L"删除第 N 行到第 M 行", L"删除指定行（如 1,3,5-8,20-）",
    L"删除前 N 行", L"删除最后 N 行", L"每 N 行删除其中第 M 行", L"删除奇数行（第 1、3、5… 行）", L"删除偶数行（第 2、4、6… 行）",
    L"删除包含关键词的行", L"删除不包含关键词的行", L"删除空白行", L"删除重复行（保留第一次出现）",
    L"删除每行前 N 个字符", L"每行只保留前 N 个字符", L"删除每行最后 N 个字符", L"删除每行关键词之前的内容", L"删除每行关键词之后的内容"};

struct BatchDeleteRule {
    int mode = kBdBefore;
    int n = 1;
    int m = 1;
    std::wstring keyword;   // keyword, or the line list for kBdList
    bool regex = false;
    bool matchCase = false;
    bool inclusive = false;  // line N itself / the keyword itself is deleted too
    PrefixSuffixScope scope = PrefixSuffixScope::CurrentDocument;
};

BatchDeleteRule g_lastBatchDelete;

struct BatchDeleteResult {
    std::wstring text;
    int totalLines = 0;
    int deletedLines = 0;
    int changedLines = 0;
    std::vector<std::pair<int, std::wstring>> removed;  // line number, what was removed (preview)
};

bool BatchDeleteUsesKeyword(int mode) {
    return mode == kBdContains || mode == kBdNotContains || mode == kBdBeforeText || mode == kBdAfterText;
}

// "1,3,5-8,20-" -> the set; an open end runs to `total`.
bool ParseLineList(const std::wstring& spec, int total, std::vector<bool>& selected, std::wstring& error) {
    selected.assign(static_cast<size_t>(total) + 2, false);
    std::wstring normalized;
    for (const wchar_t c : spec) normalized += (c == L'，' || c == L'、' || c == L';' || c == L'；' || c == L' ') ? L',' : (c == L'～' || c == L'~' || c == L'－' || c == L'—') ? L'-' : c;
    std::wistringstream parts(normalized);
    bool any = false;
    for (std::wstring part; std::getline(parts, part, L',');) {
        if (part.empty()) continue;
        const size_t dash = part.find(L'-');
        const std::wstring first = part.substr(0, dash), last = dash == std::wstring::npos ? first : part.substr(dash + 1);
        if ((!first.empty() && !std::all_of(first.begin(), first.end(), iswdigit)) || (!last.empty() && !std::all_of(last.begin(), last.end(), iswdigit))) {
            error = L"无法识别“" + part + L"”，请写成 1,3,5-8,20- 这样的形式";
            return false;
        }
        const int from = first.empty() ? 1 : _wtoi(first.c_str());
        const int to = last.empty() ? total : _wtoi(last.c_str());
        for (int line = std::max(1, from); line <= std::min(total, to); ++line) selected[static_cast<size_t>(line)] = true;
        any = true;
    }
    if (!any) error = L"填写要删除的行号，如 1,3,5-8,20-";
    return any;
}

BatchDeleteResult TransformBatchDelete(const std::wstring& text, const BatchDeleteRule& rule, std::wstring& error) {
    BatchDeleteResult result;
    const std::vector<std::wstring> lines = SplitLines(text);
    const int total = static_cast<int>(lines.size());
    result.totalLines = total;
    const int n = std::max(0, rule.n), m = std::max(0, rule.m);
    std::unique_ptr<UserRegex> pattern;
    if (BatchDeleteUsesKeyword(rule.mode)) {
        if (rule.keyword.empty()) { error = L"填写关键词"; return {}; }
        if (rule.regex) {
            try {
                pattern = std::make_unique<UserRegex>(rule.keyword, std::regex::ECMAScript | (rule.matchCase ? std::regex::flag_type{} : std::regex::icase));
            } catch (const std::regex_error& ex) {
                error = L"正则表达式无效：" + RegexErrorText(ex);
                return {};
            }
        }
    }
    // Where the keyword is in a line: start and length, or false.
    const auto find = [&](const std::wstring& line, size_t& start, size_t& length) {
        if (pattern) {
            std::wsmatch match;
            if (!pattern->Search(line, match)) return false;
            start = static_cast<size_t>(match[0].first - line.cbegin());
            length = static_cast<size_t>(match.length());
            return true;
        }
        if (rule.matchCase) start = line.find(rule.keyword);
        else {
            std::wstring lowerLine = line, lowerKey = rule.keyword;
            for (wchar_t& c : lowerLine) c = static_cast<wchar_t>(towlower(c));
            for (wchar_t& c : lowerKey) c = static_cast<wchar_t>(towlower(c));
            start = lowerLine.find(lowerKey);
        }
        length = rule.keyword.size();
        return start != std::wstring::npos;
    };
    std::vector<bool> listed;
    if (rule.mode == kBdList && !ParseLineList(rule.keyword, total, listed, error)) return {};
    if ((rule.mode == kBdBefore || rule.mode == kBdAfter || rule.mode == kBdRange || rule.mode == kBdEveryNth) && n < 1) { error = L"N 至少为 1"; return {}; }
    if (rule.mode == kBdRange && m < n) { error = L"M 不能小于 N"; return {}; }
    if (rule.mode == kBdEveryNth && (m < 1 || m > n)) { error = L"M 应在 1 到 N 之间"; return {}; }
    std::unordered_set<std::wstring> seen;
    std::vector<std::wstring> kept;
    kept.reserve(lines.size());
    for (int index = 0; index < total; ++index) {
        const int number = index + 1;
        const std::wstring& line = lines[static_cast<size_t>(index)];
        bool remove = false;
        switch (rule.mode) {
        case kBdBefore: remove = rule.inclusive ? number <= n : number < n; break;
        case kBdAfter: remove = rule.inclusive ? number >= n : number > n; break;
        case kBdRange: remove = number >= n && number <= m; break;
        case kBdList: remove = listed[static_cast<size_t>(number)]; break;
        case kBdFirst: remove = number <= n; break;
        case kBdLast: remove = number > total - n; break;
        case kBdEveryNth: remove = (index % n) + 1 == m; break;
        case kBdOdd: remove = number % 2 == 1; break;
        case kBdEven: remove = number % 2 == 0; break;
        case kBdContains:
        case kBdNotContains: {
            size_t start = 0, length = 0;
            const bool found = find(line, start, length);
            remove = rule.mode == kBdContains ? found : !found;
            break;
        }
        case kBdBlank: remove = TrimCopy(line).empty(); break;
        case kBdDuplicate: remove = !seen.insert(line).second; break;
        default: {
            // Part of the line.
            std::wstring changed = line;
            size_t start = 0, length = 0;
            switch (rule.mode) {
            case kBdCharsFirst: changed.erase(0, std::min(changed.size(), static_cast<size_t>(n))); break;
            case kBdCharsKeep: if (changed.size() > static_cast<size_t>(n)) changed.resize(static_cast<size_t>(n)); break;
            case kBdCharsLast: changed.resize(changed.size() - std::min(changed.size(), static_cast<size_t>(n))); break;
            case kBdBeforeText: if (find(line, start, length)) changed.erase(0, rule.inclusive ? start + length : start); break;
            case kBdAfterText: if (find(line, start, length)) changed.erase(rule.inclusive ? start : start + length); break;
            default: break;
            }
            if (changed != line) {
                ++result.changedLines;
                if (result.removed.size() < 500) {
                    // What went: the removed part, shown in place of the line.
                    std::wstring gone;
                    if (rule.mode == kBdCharsKeep || rule.mode == kBdAfterText) gone = L"…" + line.substr(changed.size());
                    else if (rule.mode == kBdCharsLast) gone = L"…" + line.substr(changed.size());
                    else gone = line.substr(0, line.size() - changed.size()) + L"…";
                    result.removed.emplace_back(number, gone);
                }
            }
            kept.push_back(std::move(changed));
            continue;
        }
        }
        if (remove) {
            ++result.deletedLines;
            if (result.removed.size() < 500) result.removed.emplace_back(number, line);
        } else {
            kept.push_back(line);
        }
    }
    result.text = JoinLines(kept, L"\r");
    return result;
}

struct BatchDeleteDialogState {
    BatchDeleteRule rule;
    HWND mode = nullptr, scope = nullptr, n = nullptr, m = nullptr, keyword = nullptr;
    HWND nLabel = nullptr, mLabel = nullptr, keywordLabel = nullptr;
    HWND regex = nullptr, matchCase = nullptr, inclusive = nullptr;
    HWND summary = nullptr, removed = nullptr, after = nullptr;
    bool done = false, accepted = false, populating = false;
};

enum : int { kBdMode = 50201, kBdScope, kBdN, kBdM, kBdKeyword, kBdRegex, kBdMatchCase, kBdInclusive, kBdSummary, kBdRemoved, kBdAfterBox };

bool BatchDeleteSource(int index, PrefixSuffixScope scope, CHARRANGE& range, std::wstring& text) {
    PrefixSuffixRule probe;
    probe.scope = scope;
    return PrefixSuffixSourceForDocument(index, probe, range, text);
}

void BatchDeleteReadControls(BatchDeleteDialogState& state) {
    state.rule.mode = static_cast<int>(std::max<LRESULT>(0, SendMessageW(state.mode, CB_GETCURSEL, 0, 0)));
    state.rule.scope = static_cast<PrefixSuffixScope>(std::max<LRESULT>(0, SendMessageW(state.scope, CB_GETCURSEL, 0, 0)));
    state.rule.n = _wtoi(GetWindowTextValue(state.n).c_str());
    state.rule.m = _wtoi(GetWindowTextValue(state.m).c_str());
    state.rule.keyword = GetWindowTextValue(state.keyword);
    state.rule.regex = SendMessageW(state.regex, BM_GETCHECK, 0, 0) == BST_CHECKED;
    state.rule.matchCase = SendMessageW(state.matchCase, BM_GETCHECK, 0, 0) == BST_CHECKED;
    state.rule.inclusive = SendMessageW(state.inclusive, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

// Labels and which fields take part, for the chosen way of deleting.
void BatchDeleteUpdateFields(BatchDeleteDialogState& state) {
    const int mode = state.rule.mode;
    const bool usesN = mode <= kBdEveryNth && mode != kBdList ? true : (mode == kBdCharsFirst || mode == kBdCharsKeep || mode == kBdCharsLast);
    const bool usesM = mode == kBdRange || mode == kBdEveryNth;
    const bool usesText = mode == kBdList || BatchDeleteUsesKeyword(mode);
    EnableWindow(state.n, usesN);
    EnableWindow(state.m, usesM);
    EnableWindow(state.keyword, usesText);
    EnableWindow(state.regex, BatchDeleteUsesKeyword(mode));
    EnableWindow(state.matchCase, BatchDeleteUsesKeyword(mode));
    EnableWindow(state.inclusive, mode == kBdBefore || mode == kBdAfter || mode == kBdBeforeText || mode == kBdAfterText);
    SetWindowTextW(state.nLabel, mode == kBdEveryNth ? L"每 N 行" : (mode >= kBdCharsFirst ? L"N（字符数）" : L"N（行号 / 行数）"));
    SetWindowTextW(state.mLabel, mode == kBdEveryNth ? L"删除其中第 M 行" : L"M（结束行）");
    SetWindowTextW(state.keywordLabel, mode == kBdList ? L"要删除的行号" : L"关键词");
    SetWindowTextW(state.inclusive, mode == kBdBefore || mode == kBdAfter ? L"第 N 行本身也删除" : L"关键词本身也删除");
    SendMessageW(state.keyword, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(mode == kBdList ? L"1,3,5-8,20-（20- 表示到末尾）" : L"要查找的文字"));
}

std::wstring BatchDeletePreviewList(const BatchDeleteResult& result) {
    std::wstring out;
    for (const auto& [line, text] : result.removed) {
        wchar_t number[24]{};
        swprintf_s(number, L"%5d │ ", line);
        out += number + text + L"\r\n";
    }
    if (result.removed.size() >= 500) out += L"……（只显示前 500 处）";
    return out;
}

void BatchDeleteRefresh(BatchDeleteDialogState& state) {
    if (state.populating) return;
    BatchDeleteReadControls(state);
    BatchDeleteUpdateFields(state);
    std::wstring error;
    BatchDeleteResult aggregate;
    std::wstring activeAfter;
    BatchDeleteResult activeResult;
    for (int index = 0; index < static_cast<int>(g_app.documents.size()); ++index) {
        if (state.rule.scope != PrefixSuffixScope::AllDocuments && index != g_app.activeIndex) continue;
        CHARRANGE range{};
        std::wstring source;
        if (!BatchDeleteSource(index, state.rule.scope, range, source)) continue;
        BatchDeleteResult item = TransformBatchDelete(source, state.rule, error);
        if (!error.empty()) break;
        aggregate.totalLines += item.totalLines;
        aggregate.deletedLines += item.deletedLines;
        aggregate.changedLines += item.changedLines;
        if (index == g_app.activeIndex) activeResult = std::move(item);
    }
    std::wstring summary;
    if (!error.empty()) summary = error;
    else {
        summary = L"共 " + std::to_wstring(aggregate.totalLines) + L" 行";
        if (state.rule.mode >= kBdCharsFirst) summary += L"，将修改 " + std::to_wstring(aggregate.changedLines) + L" 行";
        else summary += L"，将删除 " + std::to_wstring(aggregate.deletedLines) + L" 行，保留 " + std::to_wstring(aggregate.totalLines - aggregate.deletedLines) + L" 行";
        if (state.rule.scope == PrefixSuffixScope::AllDocuments) summary += L"（所有已打开文档合计；下方预览为当前标签）";
        if (state.rule.scope == PrefixSuffixScope::Selection) summary += L"（行号从选中的第一行算起）";
    }
    SetWindowTextW(state.summary, summary.c_str());
    SetWindowTextW(state.removed, error.empty() ? BatchDeletePreviewList(activeResult).c_str() : L"");
    std::vector<std::wstring> afterLines = SplitLines(activeResult.text);
    if (afterLines.size() > 500) { afterLines.resize(500); afterLines.push_back(L"……（只显示前 500 行）"); }
    SetWindowTextW(state.after, error.empty() ? JoinLines(afterLines, L"\r\n").c_str() : L"");
}

void BatchDeleteApply(const BatchDeleteRule& rule) {
    std::wstring error;
    int changedDocuments = 0, deleted = 0, changed = 0;
    const int active = g_app.activeIndex;
    g_app.loading = true;
    for (int index = 0; index < static_cast<int>(g_app.documents.size()); ++index) {
        if (rule.scope != PrefixSuffixScope::AllDocuments && index != active) continue;
        CHARRANGE range{};
        std::wstring source;
        if (!BatchDeleteSource(index, rule.scope, range, source)) continue;
        BatchDeleteResult item = TransformBatchDelete(source, rule, error);
        if (!error.empty()) break;
        if (item.text == source) continue;
        TabDocument& document = g_app.documents[static_cast<size_t>(index)];
        SendMessageW(document.editor, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&range));
        ReplaceEditorSelection(document.editor, item.text);  // one undo step
        { const std::wstring loaded = GetEditorRawText(document.editor); document.textHash = HashText(loaded); document.logicalLineCount = CountRealLines(loaded); document.textLength = static_cast<LONG>(loaded.size()); }
        document.modified = true;
        document.syntaxStale = true;
        MarkRecoveryDirty(index);
        UpdateTabTitle(index);
        deleted += item.deletedLines;
        changed += item.changedLines;
        ++changedDocuments;
    }
    g_app.loading = false;
    if (!error.empty()) { MessageBoxW(g_app.window, error.c_str(), kWindowTitle, MB_ICONWARNING); return; }
    if (changedDocuments == 0) { ShowNotice(L"没有需要删除的内容"); return; }
    if (TabDocument* document = ActiveDocument()) SetTimer(g_app.window, kTimerHighlight, kHighlightDelayMs, nullptr), (void)document;
    RefreshGutter();
    UpdateStatusBar();
    SetMenuState();
    ShowNotice((rule.mode >= kBdCharsFirst ? L"已修改 " + std::to_wstring(changed) + L" 行" : L"已删除 " + std::to_wstring(deleted) + L" 行") +
               L"（" + std::to_wstring(changedDocuments) + L" 个标签，可用 Ctrl+Z 撤销）");
}

LRESULT CALLBACK BatchDeleteDialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<BatchDeleteDialogState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
    case WM_CREATE: {
        state = static_cast<BatchDeleteDialogState*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        const auto font = [](HWND control, HFONT f) { SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE); return control; };
        const auto label = [&](const wchar_t* text, int x, int y, int width) {
            return font(CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_NOPREFIX, Scale(x), Scale(y), Scale(width), Scale(22), window, nullptr, g_app.instance, nullptr), g_app.uiFont);
        };
        const auto combo = [&](int id, int x, int y, int width) {
            HWND control = font(CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                Scale(x), Scale(y), Scale(width), Scale(420), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr), g_app.uiFont);
            if (g_app.darkTheme) SetWindowTheme(control, L"DarkMode_CFD", nullptr);
            return control;
        };
        const auto edit = [&](int id, int x, int y, int width, int height = 26, DWORD style = ES_AUTOHSCROLL) {
            HWND control = font(CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                Scale(x), Scale(y), Scale(width), Scale(height), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr), g_app.uiFont);
            SetWindowTheme(control, g_app.darkTheme ? L"DarkMode_CFD" : L"Explorer", nullptr);
            return control;
        };
        const auto check = [&](int id, const wchar_t* text, int x, int y, int width) {
            HWND control = font(CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                Scale(x), Scale(y), Scale(width), Scale(24), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.instance, nullptr), g_app.uiFont);
            ThemeCheckbox(control);
            return control;
        };
        label(L"删除方式", 16, 14, 200);
        state->mode = combo(kBdMode, 16, 36, 380);
        for (const wchar_t* name : kBatchDeleteModeNames) SendMessageW(state->mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
        label(L"处理范围", 412, 14, 200);
        state->scope = combo(kBdScope, 412, 36, 260);
        for (const wchar_t* item : {L"当前选中文本（按整行）", L"当前文档", L"所有已打开文档"}) SendMessageW(state->scope, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item));
        state->nLabel = label(L"N", 16, 78, 140);
        state->n = edit(kBdN, 16, 100, 130, 26, ES_AUTOHSCROLL | ES_NUMBER);
        state->mLabel = label(L"M", 162, 78, 140);
        state->m = edit(kBdM, 162, 100, 130, 26, ES_AUTOHSCROLL | ES_NUMBER);
        state->keywordLabel = label(L"关键词", 308, 78, 200);
        state->keyword = edit(kBdKeyword, 308, 100, 364);
        state->regex = check(kBdRegex, L"使用正则表达式", 16, 136, 160);
        state->matchCase = check(kBdMatchCase, L"区分大小写", 186, 136, 120);
        state->inclusive = check(kBdInclusive, L"第 N 行本身也删除", 316, 136, 260);
        state->summary = label(L"", 16, 172, 860);
        label(L"将被删除的内容（行号 │ 内容）", 16, 202, 420);
        label(L"处理后（当前标签）", 452, 202, 420);
        state->removed = edit(kBdRemoved, 16, 224, 424, 330, ES_MULTILINE | ES_READONLY | WS_VSCROLL | WS_HSCROLL | ES_AUTOHSCROLL);
        state->after = edit(kBdAfterBox, 452, 224, 424, 330, ES_MULTILINE | ES_READONLY | WS_VSCROLL | WS_HSCROLL | ES_AUTOHSCROLL);
        SendMessageW(state->removed, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.editorFont), TRUE);
        SendMessageW(state->after, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.editorFont), TRUE);
        HWND ok = font(CreateWindowExW(0, L"BUTTON", L"执行删除", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            Scale(684), Scale(570), Scale(92), Scale(30), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), g_app.instance, nullptr), g_app.uiFont);
        HWND cancel = font(CreateWindowExW(0, L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            Scale(784), Scale(570), Scale(92), Scale(30), window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), g_app.instance, nullptr), g_app.uiFont);
        ThemePushButtons({ok, cancel});
        label(L"执行后可用 Ctrl+Z 一步撤销", 16, 576, 400);
        // The last settings, with the selection as scope when something is selected.
        state->populating = true;
        CHARRANGE selection{};
        if (TabDocument* document = ActiveDocument()) SendMessageW(document->editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
        if (selection.cpMax > selection.cpMin && state->rule.scope == PrefixSuffixScope::CurrentDocument) state->rule.scope = PrefixSuffixScope::Selection;
        SendMessageW(state->mode, CB_SETCURSEL, static_cast<WPARAM>(state->rule.mode), 0);
        SendMessageW(state->scope, CB_SETCURSEL, static_cast<WPARAM>(state->rule.scope), 0);
        SetWindowTextW(state->n, std::to_wstring(state->rule.n).c_str());
        SetWindowTextW(state->m, std::to_wstring(state->rule.m).c_str());
        SetWindowTextW(state->keyword, state->rule.keyword.c_str());
        SendMessageW(state->regex, BM_SETCHECK, state->rule.regex ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(state->matchCase, BM_SETCHECK, state->rule.matchCase ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(state->inclusive, BM_SETCHECK, state->rule.inclusive ? BST_CHECKED : BST_UNCHECKED, 0);
        state->populating = false;
        BatchDeleteRefresh(*state);
        return 0;
    }
    case WM_TIMER:
        if (wParam == 1) { KillTimer(window, 1); BatchDeleteRefresh(*state); return 0; }
        break;
    case WM_COMMAND:
        if (!state) break;
        if (LOWORD(wParam) == IDOK) { BatchDeleteReadControls(*state); state->accepted = true; state->done = true; return 0; }
        if (LOWORD(wParam) == IDCANCEL) { state->done = true; return 0; }
        if (HIWORD(wParam) == CBN_SELCHANGE || HIWORD(wParam) == EN_CHANGE || HIWORD(wParam) == BN_CLICKED) SetTimer(window, 1, 150, nullptr);
        return 0;
    case WM_CLOSE:
        if (state) state->done = true;
        return 0;
    case WM_ERASEBKGND: {
        RECT client{};
        GetClientRect(window, &client);
        FillRect(reinterpret_cast<HDC>(wParam), &client, g_app.windowBrush);
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        const ThemePalette& palette = CurrentPalette();
        const HWND control = reinterpret_cast<HWND>(lParam);
        const bool box = message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX || control == state->removed || control == state->after;
        const std::wstring summary = control == state->summary ? GetWindowTextValue(control) : L"";
        const bool problem = !summary.empty() && summary.rfind(L"共 ", 0) != 0;
        SetTextColor(dc, problem ? (g_app.darkTheme ? RGB(244, 112, 103) : RGB(190, 30, 30)) : control == state->summary ? palette.statusText : palette.controlText);
        SetBkColor(dc, box ? palette.controlBackground : palette.windowBackground);
        return reinterpret_cast<LRESULT>(box ? g_app.controlBrush : g_app.windowBrush);
    }
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void OpenBatchDeleteDialog() {
    if (!ActiveDocument()) return;
    static bool registered = false;
    if (!registered) {
        WNDCLASSW klass{};
        klass.hInstance = g_app.instance;
        klass.lpfnWndProc = Guarded<BatchDeleteDialogProc>;
        klass.lpszClassName = L"MCnotepadBatchDelete";
        klass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        registered = RegisterClassW(&klass) != 0;
    }
    BatchDeleteDialogState state;
    state.rule = g_lastBatchDelete;
    RECT owner{};
    GetWindowRect(g_app.window, &owner);
    RECT frame{0, 0, Scale(892), Scale(616)};
    AdjustWindowRectExForDpi(&frame, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME, g_app.dpi);
    const int width = frame.right - frame.left, height = frame.bottom - frame.top;
    HWND dialog = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, L"MCnotepadBatchDelete", L"批量删除",
        WS_POPUP | WS_CAPTION | WS_SYSMENU, owner.left + (owner.right - owner.left - width) / 2,
        owner.top + (owner.bottom - owner.top - height) / 2, width, height, g_app.window, nullptr, g_app.instance, &state);
    if (!dialog) return;
    ApplyWindowFrameTheme(dialog);
    EnableWindow(g_app.window, FALSE);
    ShowWindow(dialog, SW_SHOW);
    MSG message{};
    ModalScope modalScope;
    while (!state.done && GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(dialog, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
    }
    if (message.message == WM_QUIT) PostQuitMessage(static_cast<int>(message.wParam));
    EnableWindow(g_app.window, TRUE);
    DestroyWindow(dialog);
    SetForegroundWindow(g_app.window);
    if (state.accepted) {
        g_lastBatchDelete = state.rule;
        if (g_lastBatchDelete.scope == PrefixSuffixScope::Selection) g_lastBatchDelete.scope = PrefixSuffixScope::CurrentDocument;
        BatchDeleteApply(state.rule);
    }
    if (TabDocument* document = ActiveDocument()) SetFocus(document->editor);
}

