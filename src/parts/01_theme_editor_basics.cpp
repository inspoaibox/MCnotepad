// Colour roles. "Chrome" is the menu bar, toolbar, tab strip and status bar;
// the active tab and the gutter share the editor colour so they read as one
// surface. `attention` marks unsaved work, the one accent the eye should catch.
struct ThemePalette {
    COLORREF windowBackground;        // chrome
    COLORREF panelBackground;         // chrome (dialogs)
    COLORREF panelBorder;             // hairlines
    COLORREF toolbarBackground;       // chrome
    COLORREF toolbarButtonBackground; // hover
    COLORREF toolbarButtonPressed;    // pressed
    COLORREF toolbarText;             // primary chrome text
    COLORREF toolbarIcon;
    COLORREF toolbarIconDisabled;
    COLORREF tabBarBackground;
    COLORREF tabBackground;
    COLORREF tabActiveBackground;     // = editor
    COLORREF tabText;                 // inactive tab text
    COLORREF tabActiveText;
    COLORREF tabClose;
    COLORREF gutterBackground;        // = editor
    COLORREF gutterText;
    COLORREF editorBackground;
    COLORREF editorText;
    COLORREF statusBackground;
    COLORREF statusText;              // secondary chrome text
    COLORREF controlBackground;
    COLORREF controlText;
    COLORREF controlBorder;
    COLORREF controlHover;
    COLORREF accent;
    COLORREF accentSoft;              // toggled-on buttons
    COLORREF syntaxTag;
    COLORREF syntaxString;
    COLORREF syntaxComment;
    COLORREF attention;               // unsaved marker
};

const ThemePalette& ThemePaletteFor(ThemeKind theme) {
    static constexpr ThemePalette palettes[] = {
        {   // Dark: neutral graphite chrome, slightly deeper editor, jade accent.
            .windowBackground = RGB(30, 32, 38), .panelBackground = RGB(30, 32, 38),
            .panelBorder = RGB(43, 46, 54), .toolbarBackground = RGB(30, 32, 38),
            .toolbarButtonBackground = RGB(44, 48, 57), .toolbarButtonPressed = RGB(54, 59, 70),
            .toolbarText = RGB(218, 221, 227), .toolbarIcon = RGB(184, 190, 200),
            .toolbarIconDisabled = RGB(84, 89, 99), .tabBarBackground = RGB(30, 32, 38),
            .tabBackground = RGB(30, 32, 38), .tabActiveBackground = RGB(23, 25, 30),
            .tabText = RGB(138, 144, 156), .tabActiveText = RGB(235, 237, 241),
            .tabClose = RGB(160, 166, 177), .gutterBackground = RGB(23, 25, 30),
            .gutterText = RGB(84, 90, 102), .editorBackground = RGB(23, 25, 30),
            .editorText = RGB(216, 220, 226), .statusBackground = RGB(30, 32, 38),
            .statusText = RGB(140, 146, 158), .controlBackground = RGB(38, 41, 48),
            .controlText = RGB(218, 221, 227), .controlBorder = RGB(60, 64, 74),
            .controlHover = RGB(44, 48, 57), .accent = RGB(63, 181, 168),
            .accentSoft = RGB(32, 60, 60), .syntaxTag = RGB(232, 125, 155),
            .syntaxString = RGB(226, 192, 120), .syntaxComment = RGB(108, 126, 124),
            .attention = RGB(229, 181, 103)
        },
        {   // Light: cool paper chrome around a white page.
            .windowBackground = RGB(243, 244, 246), .panelBackground = RGB(243, 244, 246),
            .panelBorder = RGB(222, 225, 230), .toolbarBackground = RGB(243, 244, 246),
            .toolbarButtonBackground = RGB(228, 231, 236), .toolbarButtonPressed = RGB(216, 220, 227),
            .toolbarText = RGB(36, 41, 51), .toolbarIcon = RGB(74, 82, 96),
            .toolbarIconDisabled = RGB(178, 184, 193), .tabBarBackground = RGB(243, 244, 246),
            .tabBackground = RGB(243, 244, 246), .tabActiveBackground = RGB(255, 255, 255),
            .tabText = RGB(104, 112, 125), .tabActiveText = RGB(24, 29, 38),
            .tabClose = RGB(100, 108, 120), .gutterBackground = RGB(255, 255, 255),
            .gutterText = RGB(172, 178, 188), .editorBackground = RGB(255, 255, 255),
            .editorText = RGB(32, 36, 44), .statusBackground = RGB(243, 244, 246),
            .statusText = RGB(98, 106, 119), .controlBackground = RGB(255, 255, 255),
            .controlText = RGB(36, 41, 51), .controlBorder = RGB(205, 210, 217),
            .controlHover = RGB(228, 231, 236), .accent = RGB(14, 128, 118),
            .accentSoft = RGB(214, 237, 233), .syntaxTag = RGB(184, 52, 98),
            .syntaxString = RGB(150, 98, 0), .syntaxComment = RGB(110, 128, 120),
            .attention = RGB(196, 124, 10)
        },
        {   // Eye-care green: low-contrast sage chrome, soft green page.
            .windowBackground = RGB(222, 233, 219), .panelBackground = RGB(222, 233, 219),
            .panelBorder = RGB(199, 214, 195), .toolbarBackground = RGB(222, 233, 219),
            .toolbarButtonBackground = RGB(208, 223, 204), .toolbarButtonPressed = RGB(195, 213, 191),
            .toolbarText = RGB(40, 62, 45), .toolbarIcon = RGB(62, 90, 68),
            .toolbarIconDisabled = RGB(152, 172, 152), .tabBarBackground = RGB(222, 233, 219),
            .tabBackground = RGB(222, 233, 219), .tabActiveBackground = RGB(237, 245, 234),
            .tabText = RGB(90, 112, 94), .tabActiveText = RGB(28, 48, 33),
            .tabClose = RGB(80, 104, 86), .gutterBackground = RGB(237, 245, 234),
            .gutterText = RGB(150, 170, 152), .editorBackground = RGB(237, 245, 234),
            .editorText = RGB(38, 56, 42), .statusBackground = RGB(222, 233, 219),
            .statusText = RGB(84, 106, 88), .controlBackground = RGB(246, 250, 244),
            .controlText = RGB(40, 62, 45), .controlBorder = RGB(190, 207, 186),
            .controlHover = RGB(208, 223, 204), .accent = RGB(52, 128, 82),
            .accentSoft = RGB(203, 227, 206), .syntaxTag = RGB(165, 60, 95),
            .syntaxString = RGB(130, 96, 10), .syntaxComment = RGB(100, 128, 106),
            .attention = RGB(182, 110, 20)
        },
        {   // Night blue: deep navy chrome, darker page, sky accent.
            .windowBackground = RGB(17, 28, 46), .panelBackground = RGB(17, 28, 46),
            .panelBorder = RGB(30, 46, 70), .toolbarBackground = RGB(17, 28, 46),
            .toolbarButtonBackground = RGB(29, 45, 69), .toolbarButtonPressed = RGB(37, 57, 87),
            .toolbarText = RGB(220, 230, 245), .toolbarIcon = RGB(168, 186, 212),
            .toolbarIconDisabled = RGB(68, 86, 112), .tabBarBackground = RGB(17, 28, 46),
            .tabBackground = RGB(17, 28, 46), .tabActiveBackground = RGB(12, 20, 34),
            .tabText = RGB(120, 140, 168), .tabActiveText = RGB(234, 241, 252),
            .tabClose = RGB(150, 170, 198), .gutterBackground = RGB(12, 20, 34),
            .gutterText = RGB(68, 88, 116), .editorBackground = RGB(12, 20, 34),
            .editorText = RGB(214, 225, 242), .statusBackground = RGB(17, 28, 46),
            .statusText = RGB(128, 148, 176), .controlBackground = RGB(24, 38, 60),
            .controlText = RGB(220, 230, 245), .controlBorder = RGB(44, 66, 98),
            .controlHover = RGB(29, 45, 69), .accent = RGB(98, 164, 246),
            .accentSoft = RGB(26, 50, 82), .syntaxTag = RGB(255, 137, 169),
            .syntaxString = RGB(240, 208, 121), .syntaxComment = RGB(110, 140, 130),
            .attention = RGB(240, 190, 100)
        },
        {   // Black: pure black page for OLED screens, amber accent.
            .windowBackground = RGB(10, 10, 10), .panelBackground = RGB(10, 10, 10),
            .panelBorder = RGB(38, 38, 38), .toolbarBackground = RGB(10, 10, 10),
            .toolbarButtonBackground = RGB(34, 34, 34), .toolbarButtonPressed = RGB(48, 48, 48),
            .toolbarText = RGB(230, 230, 230), .toolbarIcon = RGB(190, 190, 190),
            .toolbarIconDisabled = RGB(80, 80, 80), .tabBarBackground = RGB(10, 10, 10),
            .tabBackground = RGB(10, 10, 10), .tabActiveBackground = RGB(0, 0, 0),
            .tabText = RGB(140, 140, 140), .tabActiveText = RGB(255, 255, 255),
            .tabClose = RGB(190, 190, 190), .gutterBackground = RGB(0, 0, 0),
            .gutterText = RGB(88, 88, 88), .editorBackground = RGB(0, 0, 0),
            .editorText = RGB(230, 230, 230), .statusBackground = RGB(10, 10, 10),
            .statusText = RGB(140, 140, 140), .controlBackground = RGB(22, 22, 22),
            .controlText = RGB(230, 230, 230), .controlBorder = RGB(62, 62, 62),
            .controlHover = RGB(34, 34, 34), .accent = RGB(255, 170, 60),
            .accentSoft = RGB(60, 40, 14), .syntaxTag = RGB(255, 120, 150),
            .syntaxString = RGB(236, 196, 120), .syntaxComment = RGB(120, 130, 125),
            .attention = RGB(240, 190, 100)
        },
        {   // Mocha: warm olive-black (Monokai family), lime accent.
            .windowBackground = RGB(49, 50, 44), .panelBackground = RGB(49, 50, 44),
            .panelBorder = RGB(62, 63, 55), .toolbarBackground = RGB(49, 50, 44),
            .toolbarButtonBackground = RGB(62, 63, 55), .toolbarButtonPressed = RGB(73, 74, 64),
            .toolbarText = RGB(248, 248, 242), .toolbarIcon = RGB(200, 200, 190),
            .toolbarIconDisabled = RGB(100, 100, 90), .tabBarBackground = RGB(49, 50, 44),
            .tabBackground = RGB(49, 50, 44), .tabActiveBackground = RGB(39, 40, 34),
            .tabText = RGB(150, 150, 138), .tabActiveText = RGB(255, 255, 250),
            .tabClose = RGB(200, 200, 190), .gutterBackground = RGB(39, 40, 34),
            .gutterText = RGB(110, 108, 92), .editorBackground = RGB(39, 40, 34),
            .editorText = RGB(248, 248, 242), .statusBackground = RGB(49, 50, 44),
            .statusText = RGB(160, 158, 142), .controlBackground = RGB(56, 57, 50),
            .controlText = RGB(248, 248, 242), .controlBorder = RGB(80, 81, 70),
            .controlHover = RGB(62, 63, 55), .accent = RGB(166, 226, 46),
            .accentSoft = RGB(60, 74, 30), .syntaxTag = RGB(249, 38, 114),
            .syntaxString = RGB(230, 219, 116), .syntaxComment = RGB(117, 113, 94),
            .attention = RGB(253, 151, 31)
        },
        {   // Violet night (Dracula family): blue-grey page, purple accent.
            .windowBackground = RGB(40, 42, 54), .panelBackground = RGB(40, 42, 54),
            .panelBorder = RGB(58, 60, 78), .toolbarBackground = RGB(40, 42, 54),
            .toolbarButtonBackground = RGB(56, 58, 76), .toolbarButtonPressed = RGB(68, 71, 90),
            .toolbarText = RGB(248, 248, 242), .toolbarIcon = RGB(200, 202, 220),
            .toolbarIconDisabled = RGB(98, 102, 130), .tabBarBackground = RGB(40, 42, 54),
            .tabBackground = RGB(40, 42, 54), .tabActiveBackground = RGB(33, 34, 44),
            .tabText = RGB(140, 146, 180), .tabActiveText = RGB(255, 255, 255),
            .tabClose = RGB(200, 202, 220), .gutterBackground = RGB(33, 34, 44),
            .gutterText = RGB(90, 98, 134), .editorBackground = RGB(33, 34, 44),
            .editorText = RGB(248, 248, 242), .statusBackground = RGB(40, 42, 54),
            .statusText = RGB(150, 156, 190), .controlBackground = RGB(50, 52, 68),
            .controlText = RGB(248, 248, 242), .controlBorder = RGB(78, 82, 108),
            .controlHover = RGB(56, 58, 76), .accent = RGB(189, 147, 249),
            .accentSoft = RGB(60, 50, 96), .syntaxTag = RGB(255, 121, 198),
            .syntaxString = RGB(241, 250, 140), .syntaxComment = RGB(98, 114, 164),
            .attention = RGB(255, 184, 108)
        },
        {   // Polar (Nord family): cold slate, frost-blue accent.
            .windowBackground = RGB(46, 52, 64), .panelBackground = RGB(46, 52, 64),
            .panelBorder = RGB(59, 66, 82), .toolbarBackground = RGB(46, 52, 64),
            .toolbarButtonBackground = RGB(59, 66, 82), .toolbarButtonPressed = RGB(67, 76, 94),
            .toolbarText = RGB(216, 222, 233), .toolbarIcon = RGB(190, 198, 212),
            .toolbarIconDisabled = RGB(92, 102, 122), .tabBarBackground = RGB(46, 52, 64),
            .tabBackground = RGB(46, 52, 64), .tabActiveBackground = RGB(39, 44, 54),
            .tabText = RGB(140, 150, 170), .tabActiveText = RGB(236, 239, 244),
            .tabClose = RGB(190, 198, 212), .gutterBackground = RGB(39, 44, 54),
            .gutterText = RGB(88, 98, 120), .editorBackground = RGB(39, 44, 54),
            .editorText = RGB(216, 222, 233), .statusBackground = RGB(46, 52, 64),
            .statusText = RGB(146, 156, 176), .controlBackground = RGB(55, 62, 77),
            .controlText = RGB(216, 222, 233), .controlBorder = RGB(76, 86, 106),
            .controlHover = RGB(59, 66, 82), .accent = RGB(136, 192, 208),
            .accentSoft = RGB(50, 72, 86), .syntaxTag = RGB(216, 130, 140),
            .syntaxString = RGB(163, 190, 140), .syntaxComment = RGB(104, 116, 140),
            .attention = RGB(235, 203, 139)
        },
        {   // Deep teal (Solarized dark family).
            .windowBackground = RGB(7, 54, 66), .panelBackground = RGB(7, 54, 66),
            .panelBorder = RGB(16, 70, 84), .toolbarBackground = RGB(7, 54, 66),
            .toolbarButtonBackground = RGB(16, 70, 84), .toolbarButtonPressed = RGB(24, 84, 100),
            .toolbarText = RGB(190, 202, 200), .toolbarIcon = RGB(147, 161, 161),
            .toolbarIconDisabled = RGB(60, 96, 106), .tabBarBackground = RGB(7, 54, 66),
            .tabBackground = RGB(7, 54, 66), .tabActiveBackground = RGB(0, 43, 54),
            .tabText = RGB(110, 134, 140), .tabActiveText = RGB(238, 232, 213),
            .tabClose = RGB(147, 161, 161), .gutterBackground = RGB(0, 43, 54),
            .gutterText = RGB(70, 104, 114), .editorBackground = RGB(0, 43, 54),
            .editorText = RGB(160, 176, 176), .statusBackground = RGB(7, 54, 66),
            .statusText = RGB(120, 144, 148), .controlBackground = RGB(10, 62, 76),
            .controlText = RGB(190, 202, 200), .controlBorder = RGB(30, 88, 104),
            .controlHover = RGB(16, 70, 84), .accent = RGB(58, 152, 220),
            .accentSoft = RGB(10, 66, 96), .syntaxTag = RGB(220, 90, 130),
            .syntaxString = RGB(200, 160, 40), .syntaxComment = RGB(88, 110, 117),
            .attention = RGB(220, 150, 40)
        },
        {   // Parchment: warm sepia paper.
            .windowBackground = RGB(238, 228, 208), .panelBackground = RGB(238, 228, 208),
            .panelBorder = RGB(220, 207, 182), .toolbarBackground = RGB(238, 228, 208),
            .toolbarButtonBackground = RGB(226, 214, 190), .toolbarButtonPressed = RGB(214, 200, 172),
            .toolbarText = RGB(72, 56, 36), .toolbarIcon = RGB(104, 84, 58),
            .toolbarIconDisabled = RGB(184, 170, 146), .tabBarBackground = RGB(238, 228, 208),
            .tabBackground = RGB(238, 228, 208), .tabActiveBackground = RGB(247, 240, 224),
            .tabText = RGB(128, 108, 82), .tabActiveText = RGB(50, 38, 22),
            .tabClose = RGB(104, 84, 58), .gutterBackground = RGB(247, 240, 224),
            .gutterText = RGB(178, 162, 134), .editorBackground = RGB(247, 240, 224),
            .editorText = RGB(72, 56, 36), .statusBackground = RGB(238, 228, 208),
            .statusText = RGB(122, 102, 76), .controlBackground = RGB(252, 247, 236),
            .controlText = RGB(72, 56, 36), .controlBorder = RGB(208, 194, 166),
            .controlHover = RGB(226, 214, 190), .accent = RGB(166, 96, 32),
            .accentSoft = RGB(236, 216, 180), .syntaxTag = RGB(160, 50, 70),
            .syntaxString = RGB(120, 92, 10), .syntaxComment = RGB(136, 124, 100),
            .attention = RGB(190, 110, 10)
        },
        {   // Sky: pale blue chrome, near-white page.
            .windowBackground = RGB(228, 238, 248), .panelBackground = RGB(228, 238, 248),
            .panelBorder = RGB(204, 220, 236), .toolbarBackground = RGB(228, 238, 248),
            .toolbarButtonBackground = RGB(212, 226, 242), .toolbarButtonPressed = RGB(196, 214, 234),
            .toolbarText = RGB(30, 50, 78), .toolbarIcon = RGB(62, 90, 124),
            .toolbarIconDisabled = RGB(160, 180, 200), .tabBarBackground = RGB(228, 238, 248),
            .tabBackground = RGB(228, 238, 248), .tabActiveBackground = RGB(244, 249, 254),
            .tabText = RGB(92, 116, 146), .tabActiveText = RGB(16, 34, 60),
            .tabClose = RGB(62, 90, 124), .gutterBackground = RGB(244, 249, 254),
            .gutterText = RGB(158, 180, 204), .editorBackground = RGB(244, 249, 254),
            .editorText = RGB(30, 50, 78), .statusBackground = RGB(228, 238, 248),
            .statusText = RGB(86, 110, 140), .controlBackground = RGB(252, 254, 255),
            .controlText = RGB(30, 50, 78), .controlBorder = RGB(192, 210, 230),
            .controlHover = RGB(212, 226, 242), .accent = RGB(36, 116, 214),
            .accentSoft = RGB(208, 226, 248), .syntaxTag = RGB(176, 50, 104),
            .syntaxString = RGB(140, 96, 0), .syntaxComment = RGB(110, 130, 140),
            .attention = RGB(196, 120, 10)
        },
        {   // Sakura: soft pink.
            .windowBackground = RGB(250, 232, 238), .panelBackground = RGB(250, 232, 238),
            .panelBorder = RGB(240, 210, 220), .toolbarBackground = RGB(250, 232, 238),
            .toolbarButtonBackground = RGB(244, 218, 228), .toolbarButtonPressed = RGB(236, 202, 216),
            .toolbarText = RGB(84, 44, 60), .toolbarIcon = RGB(130, 80, 100),
            .toolbarIconDisabled = RGB(206, 176, 188), .tabBarBackground = RGB(250, 232, 238),
            .tabBackground = RGB(250, 232, 238), .tabActiveBackground = RGB(255, 246, 249),
            .tabText = RGB(150, 104, 122), .tabActiveText = RGB(60, 26, 40),
            .tabClose = RGB(130, 80, 100), .gutterBackground = RGB(255, 246, 249),
            .gutterText = RGB(204, 170, 184), .editorBackground = RGB(255, 246, 249),
            .editorText = RGB(84, 44, 60), .statusBackground = RGB(250, 232, 238),
            .statusText = RGB(140, 96, 114), .controlBackground = RGB(255, 252, 253),
            .controlText = RGB(84, 44, 60), .controlBorder = RGB(232, 196, 210),
            .controlHover = RGB(244, 218, 228), .accent = RGB(214, 82, 130),
            .accentSoft = RGB(250, 214, 228), .syntaxTag = RGB(180, 50, 100),
            .syntaxString = RGB(150, 96, 10), .syntaxComment = RGB(150, 128, 138),
            .attention = RGB(200, 110, 30)
        }
    };
    static_assert(std::size(palettes) == kThemeCount);
    return palettes[std::clamp(static_cast<int>(theme), 0, kThemeCount - 1)];
}

const ThemePalette& CurrentPalette() {
    return ThemePaletteFor(g_app.theme);
}

const wchar_t* ToolbarIconFile(int id) {
    switch (id) {
    case kIdToolbarNew: return L"new.png";
    case kIdToolbarOpen: return L"open.png";
    case kIdToolbarSave: return L"save.png";
    case kIdToolbarSaveAs: return L"saveas.png";
    case kIdToolbarClose: return L"close.png";
    case kIdToolbarUndo: return L"undo.png";
    case kIdToolbarRedo: return L"redo.png";
    case kIdToolbarFind: return L"find.png";
    case kIdToolbarReplace: return L"replace.png";
    case kIdToolbarGoto: return L"goto.png";
    case kIdToolbarFormat: return L"format.png";
    case kIdToolbarRun: return L"run.png";
    case kIdToolbarEncoding: return L"encoding.png";
    case kIdToolbarLineNumbers: return L"linenumbers.png";
    case kIdToolbarWrap: return L"wrap.png";
    case kIdToolbarTheme: return L"theme.png";
    default: return nullptr;
    }
}

void LoadToolbarIconImages() {
    wchar_t modulePath[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, modulePath, std::size(modulePath));
    if (length == 0 || length >= std::size(modulePath) || g_app.gdiplusToken == 0) return;
    const fs::path iconDirectory = fs::path(modulePath).parent_path() / L"resources" / L"icons";
    static constexpr int ids[] = {
        kIdToolbarNew, kIdToolbarOpen, kIdToolbarSave, kIdToolbarSaveAs, kIdToolbarClose,
        kIdToolbarUndo, kIdToolbarRedo, kIdToolbarFind, kIdToolbarReplace, kIdToolbarGoto,
        kIdToolbarFormat, kIdToolbarRun, kIdToolbarEncoding, kIdToolbarLineNumbers,
        kIdToolbarWrap, kIdToolbarTheme
    };
    g_app.toolbarIconImages.clear();
    g_app.toolbarIconImages.reserve(std::size(ids));
    for (int id : ids) {
        const wchar_t* fileName = ToolbarIconFile(id);
        auto image = std::make_unique<Bitmap>((iconDirectory / fileName).c_str(), FALSE);
        if (image->GetLastStatus() != Ok) image.reset();
        g_app.toolbarIconImages.push_back(std::move(image));
    }
}

Bitmap* ToolbarIconImage(int id) {
    static constexpr int ids[] = {
        kIdToolbarNew, kIdToolbarOpen, kIdToolbarSave, kIdToolbarSaveAs, kIdToolbarClose,
        kIdToolbarUndo, kIdToolbarRedo, kIdToolbarFind, kIdToolbarReplace, kIdToolbarGoto,
        kIdToolbarFormat, kIdToolbarRun, kIdToolbarEncoding, kIdToolbarLineNumbers,
        kIdToolbarWrap, kIdToolbarTheme
    };
    for (size_t i = 0; i < std::size(ids); ++i) {
        if (ids[i] == id && i < g_app.toolbarIconImages.size()) return g_app.toolbarIconImages[i].get();
    }
    return nullptr;
}

COLORREF EditorBackground() { return CurrentPalette().editorBackground; }
COLORREF EditorForeground() { return CurrentPalette().editorText; }
COLORREF GutterBackground() { return CurrentPalette().gutterBackground; }
COLORREF GutterForeground() { return CurrentPalette().gutterText; }
COLORREF ToolbarBackground() { return CurrentPalette().toolbarBackground; }
COLORREF ToolbarButtonBackground(bool pressed) {
    return pressed ? CurrentPalette().toolbarButtonPressed : CurrentPalette().toolbarButtonBackground;
}
COLORREF ToolbarTextColor() { return CurrentPalette().toolbarText; }

// Dark title bar for dark themes (Windows 10 20H1+ / 11; ignored elsewhere).
void ApplyWindowFrameTheme(HWND window) {
    if (!window) return;
    const BOOL dark = g_app.darkTheme ? TRUE : FALSE;
    constexpr DWORD kUseImmersiveDarkMode = 20;  // DWMWA_USE_IMMERSIVE_DARK_MODE
    if (SUCCEEDED(DwmSetWindowAttribute(window, kUseImmersiveDarkMode, &dark, sizeof(dark)))) {
        RedrawWindow(window, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW);
    }
}

void ApplyThemeToEditors(bool rehighlight = true) {
    const ThemePalette& palette = CurrentPalette();
    g_app.darkTheme = ThemeIsDark(g_app.theme);  // dark themes get dark window chrome
    DeleteObject(g_app.editorBrush);
    DeleteObject(g_app.toolbarBrush);
    DeleteObject(g_app.sidebarBrush);
    DeleteObject(g_app.windowBrush);
    DeleteObject(g_app.controlBrush);
    DeleteObject(g_app.statusBrush);
    g_app.editorBrush = CreateSolidBrush(palette.editorBackground);
    g_app.toolbarBrush = CreateSolidBrush(palette.toolbarBackground);
    g_app.sidebarBrush = CreateSolidBrush(palette.panelBackground);
    g_app.windowBrush = CreateSolidBrush(palette.windowBackground);
    g_app.controlBrush = CreateSolidBrush(palette.controlBackground);
    g_app.statusBrush = CreateSolidBrush(palette.statusBackground);
    for (TabDocument& document : g_app.documents) {
        ApplyEditorTheme(document.editor);
        document.highlightedLine = -1;
        document.bracketMatchStart = -1;
        document.bracketMatchEnd = -1;
        if (rehighlight) HighlightDocument(document);
        ApplyCurrentLineHighlight(document);
        ApplyBracketMatchHighlight(document, true);
    }
    if (g_app.gutter) InvalidateRect(g_app.gutter, nullptr, TRUE);
    ApplyMenuColorMode();
    RefreshChrome();
    if (g_app.settingsThemeCombo) SendMessageW(g_app.settingsThemeCombo, CB_SETCURSEL, ThemeOrderIndex(g_app.theme), 0);
    for (HWND window : {g_app.window, g_app.settingsWindow, g_app.gotoWindow}) ApplyWindowFrameTheme(window);
    FileTreeApplyTheme();
    SplitApplyTheme();
    if (g_app.window) {
        InvalidateRect(g_app.window, nullptr, TRUE);
        g_app.stateDirty = true;
    }
}

void SetThemeKind(ThemeKind theme) {
    g_app.theme = theme;
    ApplyThemeToEditors();
    PreviewThemeChanged();
}

std::wstring ToolbarLabel(int id) {
    switch (id) {
    case kIdToolbarNew: return L"新建";
    case kIdToolbarOpen: return L"打开";
    case kIdToolbarSave: return L"保存";
    case kIdToolbarSaveAs: return L"另存为";
    case kIdToolbarClose: return L"关闭";
    case kIdToolbarUndo: return L"撤销";
    case kIdToolbarRedo: return L"重做";
    case kIdToolbarFind: return L"查找";
    case kIdToolbarReplace: return L"替换";
    case kIdToolbarGoto: return L"跳转";
    case kIdToolbarFormat: return L"格式化";
    case kIdViewLivePreview: return L"预览";
    case kIdToolbarRun: return L"运行";
    case kIdToolbarEncoding: return L"编码";
    case kIdToolbarLineNumbers: return L"行号";
    case kIdToolbarWrap: return L"自动换行";
    case kIdToolbarTheme: return L"主题 ▼";
    case kIdToolbarSettings: return L"设置";
    default:
        if (id >= kIdThemeDark && id <= kIdThemeLast) return kThemeNames[id - kIdThemeDark];
        return {};
    }
}

int ToolbarButtonWidth(int id) {
    switch (id) {
    case kIdToolbarTheme:
        return 30;
    default:
        return 28;
    }
}

void ShowThemeMenu(const RECT& anchor) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendThemeMenuItems(menu);
    CheckMenuRadioItem(menu, kIdThemeDark, kIdThemeLast,
        kIdThemeDark + static_cast<int>(g_app.theme), MF_BYCOMMAND);

    TPMPARAMS params{sizeof(params), anchor};
    const int command = TrackPopupMenuEx(menu,
        TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_TOPALIGN | TPM_VERTICAL,
        anchor.left, anchor.bottom, g_app.window, &params);
    DestroyMenu(menu);
    if (command >= kIdThemeDark && command <= kIdThemeLast) {
        SetThemeKind(static_cast<ThemeKind>(command - kIdThemeDark));
        SetMenuState();
    }
}


// RichEdit only sends EN_CHANGE / EN_VSCROLL when the event mask asks for it.
// Formatting changes (theme, highlight, font) must not mark a document as
// modified, so they temporarily mute notifications with this guard.
constexpr LPARAM kEditorEventMask = ENM_CHANGE | ENM_SCROLL | ENM_SELCHANGE;

class EditorEventMute {
public:
    explicit EditorEventMute(HWND editor) : editor_(editor) {
        if (editor_) previous_ = SendMessageW(editor_, EM_SETEVENTMASK, 0, 0);
    }
    ~EditorEventMute() {
        if (editor_) SendMessageW(editor_, EM_SETEVENTMASK, 0, previous_);
    }
    EditorEventMute(const EditorEventMute&) = delete;
    EditorEventMute& operator=(const EditorEventMute&) = delete;
private:
    HWND editor_ = nullptr;
    LRESULT previous_ = 0;
};

void ApplyEditorTheme(HWND editor) {
    if (!editor) return;
    EditorEventMute mute(editor);
    // Dark scrollbars in dark themes (system theme class on Windows 10 1809+).
    SetWindowTheme(editor, g_app.darkTheme ? L"DarkMode_Explorer" : L"Explorer", nullptr);
    if (IsScintillaEditor(editor)) {
        ApplyScintillaStyles(editor);
        return;
    }
    const COLORREF background = EditorBackground();
    const COLORREF foreground = EditorForeground();
    SendMessageW(editor, EM_SETBKGNDCOLOR, 0, background);
    CHARFORMAT2W format{};
    format.cbSize = sizeof(format);
    format.dwMask = CFM_COLOR | CFM_BACKCOLOR;
    format.crTextColor = foreground;
    format.crBackColor = background;
    format.dwMask |= CFM_BOLD;  // headings may have left bold text behind
    format.dwEffects = 0;
    // SCF_DEFAULT too, so text inserted later (SetWindowText, typing) starts
    // in the theme colour without a separate colouring pass.
    SendMessageW(editor, EM_SETCHARFORMAT, SCF_DEFAULT, reinterpret_cast<LPARAM>(&format));
    SendMessageW(editor, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&format));
    InvalidateRect(editor, nullptr, TRUE);
}

void RefreshGutter() {
    if (g_app.gutter) InvalidateRect(g_app.gutter, nullptr, TRUE);
    // Scintilla tabs draw their own margins; keep their numbers' width and the
    // bookmark markers current.
    if (g_app.activeIndex >= 0 && g_app.activeIndex < static_cast<int>(g_app.documents.size())) {
        TabDocument& document = g_app.documents[static_cast<size_t>(g_app.activeIndex)];
        if (IsScintillaEditor(document.editor)) SciSyncMarginsAndMarkers(document);
    }
}

// Text Object Model access for colouring without moving the selection and
// without creating undo entries. Released automatically.
class TextDocumentRef {
public:
    explicit TextDocumentRef(HWND editor) {
        IRichEditOle* ole = nullptr;
        SendMessageW(editor, EM_GETOLEINTERFACE, 0, reinterpret_cast<LPARAM>(&ole));
        if (ole) {
            ole->QueryInterface(__uuidof(ITextDocument), reinterpret_cast<void**>(&document_));
            ole->Release();
        }
        if (document_) document_->Range(0, 0, &range_);
    }
    ~TextDocumentRef() {
        if (range_) range_->Release();
        if (document_) document_->Release();
    }
    TextDocumentRef(const TextDocumentRef&) = delete;
    TextDocumentRef& operator=(const TextDocumentRef&) = delete;
    explicit operator bool() const { return document_ != nullptr && range_ != nullptr; }
    ITextDocument* document() const { return document_; }

    // 1-based number of the real line (paragraph) containing the position.
    long ParagraphIndex(LONG position) {
        long index = 0;
        if (range_ && SUCCEEDED(range_->SetRange(position, position))) range_->GetIndex(tomParagraph, &index);
        return index;
    }

    // Character position where the real line containing `position` starts.
    // Character position where real line `index` (1-based) starts, or -1.
    LONG StartOfParagraph(long index) {
        long start = -1;
        if (range_ && index >= 1 && SUCCEEDED(range_->SetIndex(tomParagraph, index, 0))) range_->GetStart(&start);
        return static_cast<LONG>(start);
    }

    // The display line (one row on screen) around a position. Needs only the
    // layout near that position, unlike EM_LINEINDEX / EM_EXLINEFROMCHAR,
    // which lay the document out from the top down to the line asked for.
    std::pair<LONG, LONG> DisplayLineRange(LONG position) {
        long start = position, end = position;
        if (range_ && SUCCEEDED(range_->SetRange(position, position))) {
            range_->Expand(tomLine, nullptr);
            range_->GetStart(&start);
            range_->GetEnd(&end);
        }
        return {static_cast<LONG>(start), static_cast<LONG>(end)};
    }

    // Screen position of the text baseline at `position` (the line's real
    // baseline, whatever the line spacing or fonts). False if RichEdit can't say.
    bool BaselineScreenPoint(LONG position, POINT& point) {
        if (!range_ || FAILED(range_->SetRange(position, position))) return false;
        long x = 0, y = 0;
        constexpr long kAllowOffClient = 0x200;  // tomAllowOffClient: lines partly scrolled out
        if (range_->GetPoint(tomStart | TA_BASELINE | TA_LEFT | kAllowOffClient, &x, &y) != S_OK) return false;
        point = POINT{x, y};
        return true;
    }

    LONG ParagraphStart(LONG position) {
        long start = 0;
        if (range_ && SUCCEEDED(range_->SetRange(position, position)) &&
            SUCCEEDED(range_->StartOf(tomParagraph, tomMove, nullptr))) {
            range_->GetStart(&start);
        }
        return static_cast<LONG>(start);
    }

    // A font object carrying only colour and weight (everything else
    // undefined), so applying it is one call and touches nothing else.
    ITextFont* MakeStyleFont(COLORREF color, bool bold) {
        ITextFont* base = nullptr;
        ITextFont* duplicate = nullptr;
        if (!range_ || FAILED(range_->SetRange(0, 0)) || FAILED(range_->GetFont(&base)) || !base) return nullptr;
        if (SUCCEEDED(base->GetDuplicate(&duplicate)) && duplicate) {
            duplicate->Reset(tomUndefined);
            duplicate->SetForeColor(static_cast<long>(color));
            duplicate->SetBold(bold ? tomTrue : tomFalse);
        }
        base->Release();
        return duplicate;
    }

    void ApplyFont(LONG start, LONG end, ITextFont* font) {
        if (range_ && font && SUCCEEDED(range_->SetRange(start, end))) range_->SetFont(font);
    }

    void SetStyle(LONG start, LONG end, COLORREF color, bool bold) {
        if (!range_ || FAILED(range_->SetRange(start, end))) return;
        ITextFont* font = nullptr;
        if (SUCCEEDED(range_->GetFont(&font)) && font) {
            font->SetForeColor(static_cast<long>(color));
            font->SetBold(bold ? tomTrue : tomFalse);
            font->Release();
        }
    }

    void SetColor(LONG start, LONG end, COLORREF color) {
        if (!range_ || FAILED(range_->SetRange(start, end))) return;
        ITextFont* font = nullptr;
        if (SUCCEEDED(range_->GetFont(&font)) && font) {
            font->SetForeColor(static_cast<long>(color));
            font->Release();
        }
    }

    void SetBackColor(LONG start, LONG end, COLORREF color) {
        if (!range_ || FAILED(range_->SetRange(start, end))) return;
        ITextFont* font = nullptr;
        if (SUCCEEDED(range_->GetFont(&font)) && font) {
            font->SetBackColor(static_cast<long>(color));
            font->Release();
        }
    }

    void SetHidden(LONG start, LONG end, bool hidden) {
        if (!range_ || FAILED(range_->SetRange(start, end))) return;
        ITextFont* font = nullptr;
        if (SUCCEEDED(range_->GetFont(&font)) && font) {
            font->SetHidden(hidden ? tomTrue : tomFalse);
            font->Release();
        }
    }

private:
    ITextDocument* document_ = nullptr;
    ITextRange* range_ = nullptr;
};

std::wstring GetEditorRawText(HWND editor);

// The text of the document that was edited last, kept from the EN_CHANGE
// handler so folding, highlighting and bracket matching don't each copy
// megabytes out of the control again for the same keystroke.
struct EditorTextCache {
    HWND editor = nullptr;
    uint64_t hash = 0;
    std::wstring text;
} g_textCache;

void StoreEditorText(HWND editor, uint64_t hash, std::wstring&& text) {
    g_textCache.editor = editor;
    g_textCache.hash = hash;
    g_textCache.text = std::move(text);
}

// Current text of a document: the cached copy when it is provably current
// (same control, same hash as the document, same length), else a fresh one.
const std::wstring& DocumentText(const TabDocument& document, std::wstring& storage) {
    if (g_textCache.editor == document.editor && g_textCache.hash == document.textHash && document.textHash != 0) {
        GETTEXTLENGTHEX query{GTL_NUMCHARS | GTL_PRECISE, 1200};
        const LRESULT length = SendMessageW(document.editor, EM_GETTEXTLENGTHEX, reinterpret_cast<WPARAM>(&query), 0);
        if (length >= 0 && static_cast<size_t>(length) == g_textCache.text.size()) return g_textCache.text;
    }
    storage = GetEditorRawText(document.editor);
    return storage;
}

// Folds are {...} blocks spanning more than one real line. Re-detected only
// when the text changed (textHash is kept current by the EN_CHANGE handler);
// a block stays collapsed after an edit as long as its text is still hidden.
void DetectFoldRegions(TabDocument& document) {
    if (!document.editor) return;
    if (document.largeFileMode) return;
    if (document.foldTextHash != 0 && document.foldTextHash == document.textHash) return;
    const bool hadCollapsed = std::any_of(document.folds.begin(), document.folds.end(), [](const FoldRegion& region) { return region.collapsed; });
    std::wstring storage;
    const std::wstring& text = DocumentText(document, storage);
    document.folds.clear();
    document.foldTextHash = document.textHash != 0 ? document.textHash : HashText(text);
    struct Open { LONG position; int line; };
    std::vector<Open> stack;
    int line = 0;  // real line, 0-based
    for (LONG position = 0; position < static_cast<LONG>(text.size()); ++position) {
        const wchar_t character = text[static_cast<size_t>(position)];
        if (character == L'\r') {
            ++line;
        } else if (character == L'{' && (position == 0 || text[static_cast<size_t>(position - 1)] != L'\\')) {
            stack.push_back({position, line});
        } else if (character == L'}' && !stack.empty()) {
            const Open opening = stack.back();
            stack.pop_back();
            if (line > opening.line) {
                const LONG end = std::min<LONG>(static_cast<LONG>(text.size()), position + 1);
                document.folds.push_back({opening.position + 1, end, opening.line, false});
            }
        }
    }
    std::sort(document.folds.begin(), document.folds.end(), [](const FoldRegion& left, const FoldRegion& right) {
        if (left.line != right.line) return left.line < right.line;
        return left.start < right.start;
    });
    if (hadCollapsed && IsScintillaEditor(document.editor)) {
        // A block stays collapsed while its first line is still folded.
        for (FoldRegion& region : document.folds) region.collapsed = Sci(document.editor, SCI_GETFOLDEXPANDED, region.line) == 0 &&
            (Sci(document.editor, SCI_GETFOLDLEVEL, region.line) & SC_FOLDLEVELHEADERFLAG) != 0;
    } else if (hadCollapsed) {
        TextDocumentRef tom(document.editor);
        ITextRange* range = nullptr;
        if (tom && SUCCEEDED(tom.document()->Range(0, 0, &range)) && range) {
            for (FoldRegion& region : document.folds) {
                ITextFont* font = nullptr;
                long hidden = tomFalse;
                if (SUCCEEDED(range->SetRange(region.start, region.end)) && SUCCEEDED(range->GetFont(&font)) && font) {
                    font->GetHidden(&hidden);
                    font->Release();
                }
                region.collapsed = hidden == tomTrue;
            }
            range->Release();
        }
    }
}

void ApplyFoldVisibility(TabDocument& document) {
    if (!document.editor) return;
    if (IsScintillaEditor(document.editor)) {
        SciApplyFolds(document);
        return;
    }
    TextDocumentRef tom(document.editor);
    if (!tom) return;
    long freeze = 0;
    tom.document()->Undo(tomSuspend, nullptr);
    tom.document()->Freeze(&freeze);
    for (const FoldRegion& region : document.folds) {
        tom.SetHidden(region.start, region.end, region.collapsed);
    }
    tom.document()->Unfreeze(&freeze);
    tom.document()->Undo(tomResume, nullptr);
    InvalidateRect(document.editor, nullptr, TRUE);
    RefreshGutter();
}

void FoldCurrentBlock() {
    TabDocument* document = ActiveDocument();
    if (!document) return;
    DetectFoldRegions(*document);
    CHARRANGE selection{};
    SendMessageW(document->editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
    TextDocumentRef tom(document->editor);
    const int line = tom ? static_cast<int>(tom.ParagraphIndex(selection.cpMin)) - 1
                         : static_cast<int>(SendMessageW(document->editor, EM_EXLINEFROMCHAR, 0, selection.cpMin));
    auto it = std::find_if(document->folds.begin(), document->folds.end(), [line](const FoldRegion& region) {
        return region.line == line;
    });
    if (it == document->folds.end()) {
        ShowNotice(L"当前行没有可折叠代码块");
        return;
    }
    it->collapsed = !it->collapsed;
    ApplyFoldVisibility(*document);
    g_app.stateDirty = true;
}

void UnfoldAllBlocks() {
    TabDocument* document = ActiveDocument();
    if (!document) return;
    DetectFoldRegions(*document);
    for (FoldRegion& region : document->folds) region.collapsed = false;
    ApplyFoldVisibility(*document);
    // Also text hidden by a block whose braces were edited away since.
    if (IsScintillaEditor(document->editor)) Sci(document->editor, SCI_SHOWLINES, 0, Sci(document->editor, SCI_GETLINECOUNT) - 1);
    TextDocumentRef tom(document->editor);
    if (tom) {
        tom.document()->Undo(tomSuspend, nullptr);
        tom.SetHidden(0, static_cast<LONG>(GetEditorRawText(document->editor).size()) + 1, false);
        tom.document()->Undo(tomResume, nullptr);
    }
    g_app.stateDirty = true;
}

void ClearMultiCarets() {
    if (TabDocument* document = ActiveDocument()) {
        document->multiCarets.clear();
        document->rectangleSelection = false;
        InvalidateRect(document->editor, nullptr, FALSE);
    }
}

void AddNextLineCaret() {
    TabDocument* document = ActiveDocument();
    if (!document) return;
    CHARRANGE selection{};
    SendMessageW(document->editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
    LONG caret = selection.cpMax;
    const LRESULT line = SendMessageW(document->editor, EM_EXLINEFROMCHAR, 0, caret);
    const LONG lineStart = static_cast<LONG>(SendMessageW(document->editor, EM_LINEINDEX, line, 0));
    const LONG column = std::max<LONG>(0, caret - lineStart);
    const LRESULT lineCount = SendMessageW(document->editor, EM_GETLINECOUNT, 0, 0);
    if (line + 1 >= lineCount) return;
    const LONG nextStart = static_cast<LONG>(SendMessageW(document->editor, EM_LINEINDEX, line + 1, 0));
    const LONG nextLength = static_cast<LONG>(SendMessageW(document->editor, EM_LINELENGTH, nextStart, 0));
    const LONG nextCaret = nextStart + std::min(column, nextLength);
    if (document->multiCarets.empty()) document->multiCarets.push_back({caret, caret});
    if (std::none_of(document->multiCarets.begin(), document->multiCarets.end(),
        [nextCaret](const MultiCaret& value) { return value.caret == nextCaret; })) {
        document->multiCarets.push_back({nextCaret, nextCaret});
    }
    SendMessageW(document->editor, EM_SETSEL, nextCaret, nextCaret);
    InvalidateRect(document->editor, nullptr, FALSE);
}

void CreateRectangleCarets() {
    TabDocument* document = ActiveDocument();
    if (!document) return;
    CHARRANGE selection{};
    SendMessageW(document->editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
    if (selection.cpMin == selection.cpMax) {
        document->multiCarets.clear();
        document->multiCarets.push_back({selection.cpMin, selection.cpMax});
        document->rectangleSelection = true;
        InvalidateRect(document->editor, nullptr, FALSE);
        return;
    }
    const LONG firstLine = static_cast<LONG>(SendMessageW(document->editor, EM_EXLINEFROMCHAR, 0, selection.cpMin));
    const LONG lastLine = static_cast<LONG>(SendMessageW(document->editor, EM_EXLINEFROMCHAR, 0, selection.cpMax));
    const LONG firstStart = static_cast<LONG>(SendMessageW(document->editor, EM_LINEINDEX, firstLine, 0));
    const LONG lastStart = static_cast<LONG>(SendMessageW(document->editor, EM_LINEINDEX, lastLine, 0));
    const LONG leftColumn = selection.cpMin - firstStart;
    const LONG rightColumn = std::max(leftColumn, selection.cpMax - lastStart);
    document->multiCarets.clear();
    for (LONG line = firstLine; line <= lastLine; ++line) {
        const LONG start = static_cast<LONG>(SendMessageW(document->editor, EM_LINEINDEX, line, 0));
        if (start < 0) continue;
        const LONG length = static_cast<LONG>(SendMessageW(document->editor, EM_LINELENGTH, start, 0));
        const LONG a = start + std::min(leftColumn, length);
        const LONG b = start + std::min(rightColumn, length);
        document->multiCarets.push_back({a, b});
    }
    document->rectangleSelection = true;
    SendMessageW(document->editor, EM_SETSEL, selection.cpMin, selection.cpMin);
    InvalidateRect(document->editor, nullptr, FALSE);
}

// Tells the main window that the text changed. Multi-caret edits run with
// the editor's notifications muted (one per caret would re-highlight and
// re-hash each time), so this one call marks the tab modified, dirties the
// recovery snapshot and schedules re-highlighting.
void NotifyEditorTextChanged(HWND editor) {
    HWND parent = GetParent(editor);
    if (!parent) return;
    SendMessageW(parent, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(editor), EN_CHANGE), reinterpret_cast<LPARAM>(editor));
}

LONG EditorTextLength(HWND editor) {
    GETTEXTLENGTHEX query{GTL_NUMCHARS | GTL_PRECISE, 1200};
    return static_cast<LONG>(std::max<LRESULT>(0, SendMessageW(editor, EM_GETTEXTLENGTHEX, reinterpret_cast<WPARAM>(&query), 0)));
}

// Edits every caret's range, from the last one back so earlier positions stay
// valid, then moves each caret by the net change of the ranges before it.
// `removeAround` widens an empty range by one character (Backspace/Delete).
bool EditAtMultiCarets(HWND editor, const std::wstring& replacement, int removeAround) {
    TabDocument* document = ActiveDocument();
    if (!document || document->multiCarets.size() < 2) return false;
    const LONG length = EditorTextLength(editor);
    struct Edit { LONG start, end; };
    std::vector<Edit> edits;
    for (const MultiCaret& caret : document->multiCarets) {
        LONG start = std::clamp(std::min(caret.anchor, caret.caret), 0L, length);
        LONG end = std::clamp(std::max(caret.anchor, caret.caret), 0L, length);
        if (start == end && removeAround < 0) start = std::max<LONG>(0, start - 1);
        if (start == end && removeAround > 0) end = std::min(length, end + 1);
        edits.push_back({start, end});
    }
    std::sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b) { return a.start < b.start; });
    // Overlapping ranges (two carets next to each other) become one edit.
    std::vector<Edit> merged;
    for (const Edit& edit : edits) {
        if (!merged.empty() && edit.start <= merged.back().end) merged.back().end = std::max(merged.back().end, edit.end);
        else merged.push_back(edit);
    }
    {
        EditorEventMute mute(editor);
        for (auto it = merged.rbegin(); it != merged.rend(); ++it) {
            SendMessageW(editor, EM_SETSEL, it->start, it->end);
            SendMessageW(editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(replacement.c_str()));
        }
    }
    const LONG inserted = static_cast<LONG>(replacement.size());
    std::vector<MultiCaret> carets;
    LONG shift = 0;
    for (const Edit& edit : merged) {
        const LONG position = edit.start + shift + inserted;
        carets.push_back({position, position});
        shift += inserted - (edit.end - edit.start);
    }
    document->multiCarets = std::move(carets);
    if (document->multiCarets.size() < 2) document->multiCarets.clear();
    const LONG caret = document->multiCarets.empty() ? merged.front().start + inserted : document->multiCarets.front().caret;
    SendMessageW(editor, EM_SETSEL, caret, caret);
    NotifyEditorTextChanged(editor);
    InvalidateRect(editor, nullptr, FALSE);
    return true;
}

bool ApplyMultiCaretReplacement(HWND editor, const std::wstring& replacement) {
    return EditAtMultiCarets(editor, replacement, 0);
}

bool ApplyMultiCaretBackspace(HWND editor, bool forward) {
    return EditAtMultiCarets(editor, L"", forward ? 1 : -1);
}

void DrawMultiCaretOverlay(HWND editor) {
    TabDocument* document = ActiveDocument();
    if (!document || document->editor != editor || document->multiCarets.size() < 2) return;
    HDC dc = GetDC(editor);
    if (!dc) return;
    HPEN pen = CreatePen(PS_SOLID, std::max(1, Scale(1)), CurrentPalette().accent);
    HPEN old = static_cast<HPEN>(SelectObject(dc, pen));
    for (const MultiCaret& range : document->multiCarets) {
        if (range.anchor != range.caret) continue;
        POINT point{};
        SendMessageW(editor, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&point), range.caret);
        MoveToEx(dc, point.x, point.y, nullptr);
        LineTo(dc, point.x, point.y + Scale(18));
    }
    SelectObject(dc, old);
    DeleteObject(pen);
    ReleaseDC(editor, dc);
}

void RecordMacroText(const std::wstring& text) {
    if (g_app.macroRecording && !g_app.macroPlaying && !text.empty())
        g_app.macroActions.push_back({false, 0, text});
}

void RecordMacroCommand(UINT command) {
    if (!g_app.macroRecording || g_app.macroPlaying || command == kIdMacroToggle ||
        command == kIdMacroPlay || command == kIdMacroClear) return;
    g_app.macroActions.push_back({true, command, {}});
}

void ToggleMacroRecording() {
    if (g_app.macroRecording) {
        g_app.macroRecording = false;
        ShowNotice(L"宏录制已停止，共记录 " + std::to_wstring(g_app.macroActions.size()) + L" 个动作");
    } else {
        g_app.macroActions.clear();
        g_app.macroRecording = true;
        ShowNotice(L"宏录制已开始");
    }
}

void PlayMacro() {
    if (g_app.macroActions.empty() || g_app.macroPlaying) {
        ShowNotice(L"没有可播放的宏");
        return;
    }
    g_app.macroPlaying = true;
    const std::vector<MacroAction> actions = g_app.macroActions;
    for (const MacroAction& action : actions) {
        if (action.command) SendMessageW(g_app.window, WM_COMMAND, action.commandId, 0);
        else if (HWND editor = ActiveEditor()) {
            if (!ApplyMultiCaretReplacement(editor, action.text))
                SendMessageW(editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(action.text.c_str()));
        }
    }
    g_app.macroPlaying = false;
    ShowNotice(L"宏播放完成");
}

void SetSelectionColor(HWND editor, LONG start, LONG end, COLORREF color) {
    CHARRANGE range{start, end};
    SendMessageW(editor, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&range));
    CHARFORMAT2W format{};
    format.cbSize = sizeof(format);
    format.dwMask = CFM_COLOR;
    format.crTextColor = color;
    SendMessageW(editor, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&format));
}

uint64_t HashText(std::wstring_view text) {
    uint64_t hash = 1469598103934665603ull;  // FNV-1a
    for (const wchar_t c : text) {
        hash ^= static_cast<uint64_t>(c);
        hash *= 1099511628211ull;
    }
    return hash ^ text.size();
}

std::wstring GetEditorRawText(HWND editor);

// Text exactly as RichEdit stores it (one character per line break), so string
// offsets match RichEdit character positions.
std::wstring GetEditorRawText(HWND editor) {
    EnsureEditorLoaded(editor);
    GETTEXTLENGTHEX lengthQuery{GTL_NUMCHARS | GTL_PRECISE, 1200};
    const LRESULT length = SendMessageW(editor, EM_GETTEXTLENGTHEX,
        reinterpret_cast<WPARAM>(&lengthQuery), 0);
    if (length <= 0) return {};
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    GETTEXTEX query{};
    query.cb = static_cast<DWORD>(text.size() * sizeof(wchar_t));
    query.flags = GT_DEFAULT;
    query.codepage = 1200;
    const LRESULT copied = SendMessageW(editor, EM_GETTEXTEX,
        reinterpret_cast<WPARAM>(&query), reinterpret_cast<LPARAM>(text.data()));
    text.resize(static_cast<size_t>(std::max<LRESULT>(0, copied)));
    return text;
}

// ---- Large text into RichEdit -------------------------------------------------------------
// EM_STREAMIN is the only fast way to put a lot of text into RichEdit: 20 MB
// takes about 4 s, while EM_REPLACESEL, WM_SETTEXT and EM_SETTEXTEX with the
// same text run for about 6 minutes (measured on Windows 11), with the window
// "not responding" all along. Everything that can insert large text uses
// these helpers.
struct EditorWideStream {
    const wchar_t* data = nullptr;
    size_t bytes = 0;
    size_t offset = 0;
};

DWORD CALLBACK StreamWideText(DWORD_PTR cookie, LPBYTE buffer, LONG requested, LONG* written) {
    if (!written) return ERROR_INVALID_PARAMETER;
    *written = 0;
    auto* stream = reinterpret_cast<EditorWideStream*>(cookie);
    if (!stream || !buffer || requested <= 0 || stream->offset >= stream->bytes) return 0;
    const size_t count = std::min<size_t>(stream->bytes - stream->offset, static_cast<size_t>(requested));
    std::memcpy(buffer, reinterpret_cast<const BYTE*>(stream->data) + stream->offset, count);
    stream->offset += count;
    *written = static_cast<LONG>(count);
    return 0;
}

// Streams text in; with SFF_SELECTION it replaces the selection like
// EM_REPLACESEL (one undo step, the selection's formatting), otherwise it
// replaces the whole document. Returns how much of the text went in.
size_t StreamIntoEditor(HWND editor, std::wstring_view text, bool selection) {
    EditorWideStream stream{text.data(), text.size() * sizeof(wchar_t), 0};
    EDITSTREAM editStream{};
    editStream.dwCookie = reinterpret_cast<DWORD_PTR>(&stream);
    editStream.pfnCallback = StreamWideText;
    SendMessageW(editor, EM_STREAMIN, SF_TEXT | SF_UNICODE | (selection ? SFF_SELECTION : 0), reinterpret_cast<LPARAM>(&editStream));
    return stream.offset / sizeof(wchar_t);
}

constexpr size_t kStreamedInsertChars = 64 * 1024;

// While an editor with keyboard focus receives streamed text, RichEdit tags
// it with the active keyboard's language, so with a Chinese layout Latin text
// ends up in a CJK (proportional) font. Focus is parked on the parent meanwhile.
class StreamFocusGuard {
public:
    explicit StreamFocusGuard(HWND editor) : editor_(GetFocus() == editor ? editor : nullptr) {
        if (editor_) SetFocus(GetParent(editor_));
    }
    ~StreamFocusGuard() {
        if (editor_) SetFocus(editor_);
    }
    StreamFocusGuard(const StreamFocusGuard&) = delete;
    StreamFocusGuard& operator=(const StreamFocusGuard&) = delete;
private:
    HWND editor_;
};

// EM_REPLACESEL(TRUE, text) that stays fast for large text.
void ReplaceEditorSelection(HWND editor, std::wstring_view text) {
    if (!editor) return;
    if (IsScintillaEditor(editor)) {
        SciReplaceSelection(editor, text);
        return;
    }
    if (text.size() >= kStreamedInsertChars) {
        // The whole text of a large-file tab (Replace All, a tool replacing
        // everything): it has no undo anyway, so empty it and load as when
        // opening, about half the time of replacing in place.
        CHARRANGE selection{};
        SendMessageW(editor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
        for (TabDocument& document : g_app.documents) {
            if (document.editor != editor || !document.largeFileMode) continue;
            if (selection.cpMin != 0 || selection.cpMax < EditorTextLength(editor)) break;
            const LRESULT mask = SendMessageW(editor, EM_SETEVENTMASK, 0, 0);
            {
                StreamFocusGuard focus(editor);
                SetWindowTextW(editor, L"");
                LoadDocumentText(document, std::wstring(text), true);
            }
            SendMessageW(editor, EM_SETEVENTMASK, 0, mask);
            document.textLength = -1;  // so the EN_CHANGE below counts as an edit
            if ((mask & ENM_CHANGE) != 0) {
                // Posted: handling it makes RichEdit lay out the whole new text
                // (seconds at 20 MB); done after this call returns, the window
                // gets a chance to answer in between.
                PostMessageW(GetParent(editor), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(editor), EN_CHANGE), reinterpret_cast<LPARAM>(editor));
            }
            return;
        }
        // Like loading a file: no repaint or notification per streamed chunk
        // (that alone made a 20 MB paste take 10-20 s instead of about 4 s),
        // then one EN_CHANGE for the whole insertion.
        StreamFocusGuard focus(editor);
        SendMessageW(editor, WM_SETREDRAW, FALSE, 0);
        const LRESULT mask = SendMessageW(editor, EM_SETEVENTMASK, 0, 0);
        // RichEdit lays text out as it arrives, and a full-size control makes
        // that cost more than the insertion itself (20 MB: about 10 s, against
        // about 4 s at 1x1). Shrink it while streaming, with the parent's
        // painting held so nothing flashes, then put it back.
        HWND parent = GetParent(editor);
        RECT rect{};
        GetWindowRect(editor, &rect);
        MapWindowPoints(nullptr, parent, reinterpret_cast<POINT*>(&rect), 2);
        SendMessageW(parent, WM_SETREDRAW, FALSE, 0);
        SetWindowPos(editor, nullptr, 0, 0, 1, 1, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        const size_t inserted = StreamIntoEditor(editor, text, true);
        SetWindowPos(editor, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        SendMessageW(parent, WM_SETREDRAW, TRUE, 0);
        SendMessageW(editor, EM_SETEVENTMASK, 0, mask);
        SendMessageW(editor, WM_SETREDRAW, TRUE, 0);
        RedrawWindow(parent, nullptr, nullptr, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
        if (inserted > 0) {
            if ((mask & ENM_CHANGE) != 0) {
                SendMessageW(GetParent(editor), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(editor), EN_CHANGE), reinterpret_cast<LPARAM>(editor));
            }
            return;  // only fall back when nothing went in, so text is never inserted twice
        }
    }
    const std::wstring copy(text);
    SendMessageW(editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(copy.c_str()));
}

// Pastes the clipboard's text through ReplaceEditorSelection when it is
// large; returns false to leave small pastes to RichEdit (EM_PASTESPECIAL).
bool PasteLargeClipboardText(HWND editor) {
    if (IsScintillaEditor(editor)) return false;  // Scintilla pastes megabytes quickly itself
    if ((GetWindowLongW(editor, GWL_STYLE) & ES_READONLY) != 0) return false;
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(editor)) return false;
    std::wstring text;
    if (HANDLE data = GetClipboardData(CF_UNICODETEXT)) {
        if (const auto* chars = static_cast<const wchar_t*>(GlobalLock(data))) {
            const size_t capacity = GlobalSize(data) / sizeof(wchar_t);
            if (capacity >= kStreamedInsertChars) text.assign(chars, wcsnlen(chars, capacity));
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
    if (text.size() < kStreamedInsertChars) return false;
    HCURSOR previous = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    ReplaceEditorSelection(editor, text);
    SendMessageW(editor, EM_SCROLLCARET, 0, 0);
    SetCursor(previous);
    return true;
}

std::wstring LowerInvariantSyntax(std::wstring_view text) {
    std::wstring result(text);
    if (!result.empty()) {
        LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, text.data(), static_cast<int>(text.size()),
            result.data(), static_cast<int>(result.size()), nullptr, nullptr, 0);
    }
    return result;
}

