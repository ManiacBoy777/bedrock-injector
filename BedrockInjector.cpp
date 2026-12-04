// Bedrock Injector - standalone version of the injector page built
// into our BedrockLauncher combo app, as a single self-contained
// exe (native Win32, statically linked CRT - no .NET, no runtime
// DLLs to install).
//
// v2 restyles it after BedrockLauncher's Play page (the "Minecraft
// Launcher" look), using the app's OWN assets, extracted from the
// BedrockLauncher repo and embedded in this exe:
//   - the Play-button panel images (MainPagePlayButton*.png) drawn
//     like the BigGreenButton style: Minecraft Ten font, white text
//     with a hard drop shadow, font grows 26 -> 27 on hover/press,
//     button shadow underneath, 50% opacity while busy
//   - the "Bedrock Edition" logo at the top center
//   - the Play screen's key-art background (Original theme image),
//     cover-fit like the page's ImageBrush
//   - the solid #262626 bottom bar, with the green button centered
//     and overlapping its top edge by 8px, exactly like the page
//   - Noto Sans (the app's UI font) for all other text, and the
//     app's exact palette: Background.Tertiary #202020, panels
//     #262626, PrimaryText #FFFFFF, SecondaryText #C1C8C8,
//     TertiaryText #979797, default button #292929 / border #707070
// v4 (Ryan's tweak): no Windows title bar at all - the window is
// borderless (WS_POPUP) so the key art runs edge to edge, with a
// single close button floating over the art in the top-right
// corner. The window is dragged by its background (WM_NCHITTEST
// returns HTCAPTION outside the buttons).
//
// v3 (Ryan's tweaks): compact window (~1/3 the v2 area), NO DLL
// pre-selected (starts empty; the picker still opens in
// C:\Users\rkm07\muse\borion), the DLL details panel restyled as a
// translucent game-style panel with the bedrock block icon (like
// the launcher's installation selector), and "Choose DLL..." is
// now a smaller version of the green Inject button. Inject
// launches Minecraft first if it is not running, waits for it,
// then injects via the LoadLibrary remote-thread method.

#include <Windows.h>
#include <Shellapi.h>
#include <TlHelp32.h>
#include <CommDlg.h>
#include <Shlwapi.h>
#include <gdiplus.h>

#include <algorithm>
#include <string>

namespace {

    constexpr wchar_t kDllDir[] = L"C:\\Users\\rkm07\\muse\\borion\\";
    constexpr wchar_t kGameExeName[] = L"Minecraft.Windows.exe";
    constexpr wchar_t kAppUserModelId[] = L"Microsoft.MinecraftUWP_8wekyb3d8bbwe!Game";

    // Resource ids (mirror BedrockInjector.rc).
    constexpr int IDR_BTN_NORMAL = 101;
    constexpr int IDR_BTN_OVER = 102;
    constexpr int IDR_BTN_PRESSED = 103;
    constexpr int IDR_BTN_FOCUS = 104;
    constexpr int IDR_LOGO = 105;
    constexpr int IDR_BG = 106;
    constexpr int IDR_FONT_MCTEN = 107;
    constexpr int IDR_FONT_NOTO = 108;
    constexpr int IDR_FONT_NOTO_SB = 109;
    constexpr int IDR_ICON = 110;
    constexpr int IDI_APPICON = 201;

    // BedrockLauncher palette (Resources/styles/values/base_values.xaml).
    const Gdiplus::Color kPanel(255, 0x26, 0x26, 0x26);        // Background.Primary
    const Gdiplus::Color kSeparator(255, 0x5C, 0x5C, 0x5C);    // Seperator.Background
    const Gdiplus::Color kTextPrimary(255, 0xFF, 0xFF, 0xFF);  // PrimaryText.Foreground
    const Gdiplus::Color kTextSecondary(255, 0xC1, 0xC8, 0xC8); // SecondaryText.Foreground
    const Gdiplus::Color kTextTertiary(255, 0x97, 0x97, 0x97); // TertiaryText.Foreground
    // Layout (compact v3: 560x340 client, ~1/3 of v2's area).
    constexpr int kClientW = 560;
    constexpr int kClientH = 340;
    constexpr int kLogoY = 10;
    constexpr int kLogoH = 46;
    constexpr int kSubtitleY = 58;
    constexpr RECT kPanelRect{ 30, 88, 30 + 500, 88 + 104 };
    constexpr RECT kPickRect{ 358, 112, 358 + 156, 112 + 36 };
    constexpr int kBarY = kClientH - 52;
    constexpr RECT kInjectRect{ 170, kBarY - 6, 170 + 220, kBarY - 6 + 50 };
    constexpr RECT kCloseRect{ kClientW - 42, 10, kClientW - 10, 10 + 32 };

    HWND g_hwnd = nullptr;

    Gdiplus::Bitmap* g_bgImg = nullptr;
    Gdiplus::Bitmap* g_logoImg = nullptr;
    Gdiplus::Bitmap* g_iconImg = nullptr;
    Gdiplus::Bitmap* g_btnImg[4] = {}; // normal, over, pressed, focus-over

    Gdiplus::PrivateFontCollection g_fonts;
    Gdiplus::Font* g_fontBtn = nullptr;
    Gdiplus::Font* g_fontBtnHover = nullptr;
    Gdiplus::Font* g_fontPick = nullptr;
    Gdiplus::Font* g_fontPickHover = nullptr;
    Gdiplus::Font* g_fontMcTenSub = nullptr;
    Gdiplus::Font* g_fontName = nullptr;
    Gdiplus::Font* g_fontBody = nullptr;
    Gdiplus::Font* g_fontSmall = nullptr;

    std::wstring g_selectedDll;
    std::wstring g_dllNameText = L"(none selected)";
    std::wstring g_dllPathText;
    std::wstring g_gameStateText = L"Minecraft: ?";
    std::wstring g_statusText;
    bool g_busy = false;
    bool g_hoverInject = false;
    bool g_hoverPick = false;
    bool g_hoverClose = false;
    bool g_pressInject = false;
    bool g_pressPick = false;
    bool g_pressClose = false;

    // ---- resource loading -------------------------------------------------

    bool load_resource_blob(int id, const void*& data, DWORD& size) {
        HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
        if (!res) return false;
        size = SizeofResource(nullptr, res);
        HGLOBAL handle = LoadResource(nullptr, res);
        if (!handle || size == 0) return false;
        data = LockResource(handle);
        return data != nullptr;
    }

    Gdiplus::Bitmap* load_image_resource(int id) {
        const void* data = nullptr;
        DWORD size = 0;
        if (!load_resource_blob(id, data, size)) return nullptr;
        IStream* stream = SHCreateMemStream(static_cast<const BYTE*>(data), size);
        if (!stream) return nullptr;
        Gdiplus::Bitmap* bmp = Gdiplus::Bitmap::FromStream(stream);
        stream->Release();
        if (bmp && bmp->GetLastStatus() != Gdiplus::Ok) {
            delete bmp;
            return nullptr;
        }
        return bmp;
    }

    void add_font_resource(int id) {
        const void* data = nullptr;
        DWORD size = 0;
        if (load_resource_blob(id, data, size)) {
            g_fonts.AddMemoryFont(data, static_cast<INT>(size));
        }
    }

    Gdiplus::Font* make_font(const wchar_t* family, float sizePx, Gdiplus::FontStyle style = Gdiplus::FontStyleRegular) {
        Gdiplus::FontFamily fam(family, &g_fonts);
        if (fam.GetLastStatus() != Gdiplus::Ok) {
            return new Gdiplus::Font(Gdiplus::FontFamily::GenericSansSerif(), sizePx, style, Gdiplus::UnitPixel);
        }
        return new Gdiplus::Font(&fam, sizePx, style, Gdiplus::UnitPixel);
    }

    void load_assets() {
        g_bgImg = load_image_resource(IDR_BG);
        g_logoImg = load_image_resource(IDR_LOGO);
        g_iconImg = load_image_resource(IDR_ICON);
        g_btnImg[0] = load_image_resource(IDR_BTN_NORMAL);
        g_btnImg[1] = load_image_resource(IDR_BTN_OVER);
        g_btnImg[2] = load_image_resource(IDR_BTN_PRESSED);
        g_btnImg[3] = load_image_resource(IDR_BTN_FOCUS);

        add_font_resource(IDR_FONT_MCTEN);
        add_font_resource(IDR_FONT_NOTO);
        add_font_resource(IDR_FONT_NOTO_SB);

        g_fontBtn = make_font(L"Minecraft Ten", 23.0f);
        g_fontBtnHover = make_font(L"Minecraft Ten", 24.0f);
        g_fontPick = make_font(L"Minecraft Ten", 14.0f);
        g_fontPickHover = make_font(L"Minecraft Ten", 15.0f);
        g_fontMcTenSub = make_font(L"Minecraft Ten", 14.0f);
        g_fontName = make_font(L"Noto Sans Semibold", 16.0f);
        g_fontBody = make_font(L"Noto Sans", 12.0f);
        g_fontSmall = make_font(L"Noto Sans", 11.0f);
    }

    // ---- game / injection (unchanged from v1) ------------------------------

    std::wstring file_name_of(const std::wstring& path) {
        const auto pos = path.find_last_of(L'\\');
        return pos == std::wstring::npos ? path : path.substr(pos + 1);
    }

    DWORD find_game_pid() {
        DWORD pid = 0;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return 0;
        PROCESSENTRY32W entry{ sizeof(entry) };
        if (Process32FirstW(snap, &entry)) {
            do {
                if (_wcsicmp(entry.szExeFile, kGameExeName) == 0) {
                    pid = entry.th32ProcessID;
                    break;
                }
            } while (Process32NextW(snap, &entry));
        }
        CloseHandle(snap);
        return pid;
    }

    void repaint() {
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
    }

    void set_status(const std::wstring& text) {
        g_statusText = text;
        repaint();
    }

    void refresh_game_state() {
        const std::wstring next = find_game_pid() ? L"Minecraft: RUNNING" : L"Minecraft: not running";
        if (next != g_gameStateText) {
            g_gameStateText = next;
            repaint();
        }
    }

    void set_selected_dll(const std::wstring& path) {
        g_selectedDll = path;
        g_dllNameText = file_name_of(path);
        g_dllPathText = path;
        set_status(L"Ready. Press Inject when you are.");
    }

    void pick_dll() {
        wchar_t buffer[32768] = {};
        if (!g_selectedDll.empty()) {
            wcsncpy_s(buffer, g_selectedDll.c_str(), _TRUNCATE);
        }
        std::wstring initialDir = kDllDir;
        if (!g_selectedDll.empty()) {
            const auto pos = g_selectedDll.find_last_of(L'\\');
            if (pos != std::wstring::npos) initialDir = g_selectedDll.substr(0, pos);
        }

        OPENFILENAMEW ofn{ sizeof(ofn) };
        ofn.hwndOwner = g_hwnd;
        ofn.lpstrFilter = L"DLL files (*.dll)\0*.dll\0All files (*.*)\0*.*\0";
        ofn.lpstrFile = buffer;
        ofn.nMaxFile = static_cast<DWORD>(sizeof(buffer) / sizeof(buffer[0]));
        ofn.lpstrInitialDir = initialDir.c_str();
        ofn.lpstrTitle = L"Choose the client DLL to inject";
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
        if (GetOpenFileNameW(&ofn)) {
            set_selected_dll(buffer);
        }
    }

    bool inject_into(DWORD pid, const std::wstring& dllPath, std::wstring& error) {
        HANDLE process = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION
            | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid);
        if (!process) {
            error = L"OpenProcess failed (run Bedrock Injector as administrator?).";
            return false;
        }

        const std::size_t bytes = (dllPath.size() + 1) * sizeof(wchar_t);
        void* remote = VirtualAllocEx(process, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!remote) {
            error = L"VirtualAllocEx failed.";
            CloseHandle(process);
            return false;
        }

        bool ok = false;
        if (WriteProcessMemory(process, remote, dllPath.c_str(), bytes, nullptr)) {
            const auto loadLibrary = reinterpret_cast<LPTHREAD_START_ROUTINE>(
                GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
            HANDLE thread = CreateRemoteThread(process, nullptr, 0, loadLibrary, remote, 0, nullptr);
            if (thread) {
                WaitForSingleObject(thread, 15000);
                DWORD exitCode = 0;
                GetExitCodeThread(thread, &exitCode);
                ok = exitCode != 0;
                if (!ok) error = L"LoadLibrary returned null in the game process.";
                CloseHandle(thread);
            } else {
                error = L"CreateRemoteThread failed.";
            }
        } else {
            error = L"WriteProcessMemory failed.";
        }

        VirtualFreeEx(process, remote, 0, MEM_RELEASE);
        CloseHandle(process);
        return ok;
    }

    void launch_game() {
        ShellExecuteW(nullptr, L"open", L"explorer.exe",
                      (std::wstring(L"shell:AppsFolder\\") + kAppUserModelId).c_str(),
                      nullptr, SW_SHOWNORMAL);
    }

    void wait_with_pump(DWORD ms) {
        const ULONGLONG end = GetTickCount64() + ms;
        while (GetTickCount64() < end) {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            Sleep(10);
        }
    }

    void do_inject() {
        if (g_selectedDll.empty() || GetFileAttributesW(g_selectedDll.c_str()) == INVALID_FILE_ATTRIBUTES) {
            set_status(L"Choose a DLL first (the button above).");
            return;
        }
        g_busy = true;
        repaint();
        DWORD pid = find_game_pid();
        if (!pid) {
            set_status(L"Launching Minecraft, waiting for it to start...");
            launch_game();
            for (int i = 0; i < 90 && !pid; ++i) {
                wait_with_pump(1000);
                pid = find_game_pid();
            }
            if (!pid) {
                set_status(L"Minecraft did not start within 90 seconds.");
                g_busy = false;
                refresh_game_state();
                repaint();
                return;
            }
            wait_with_pump(4000); // let the game get its window/rendering up
        }
        std::wstring error;
        if (inject_into(pid, g_selectedDll, error)) {
            set_status(L"Injected " + file_name_of(g_selectedDll) + L" - switch to the game and press INSERT for the menu.");
        } else {
            set_status(L"Injection failed: " + error);
        }
        g_busy = false;
        refresh_game_state();
        repaint();
    }

    // ---- drawing ------------------------------------------------------------

    // Draws an image cover-fit (UniformToFill) into the target rect.
    void draw_cover(Gdiplus::Graphics& g, Gdiplus::Bitmap* img, const Gdiplus::RectF& target) {
        if (!img) return;
        const float iw = static_cast<float>(img->GetWidth());
        const float ih = static_cast<float>(img->GetHeight());
        const float scale = std::max(target.Width / iw, target.Height / ih);
        const float dw = iw * scale, dh = ih * scale;
        const Gdiplus::RectF dest(target.X + (target.Width - dw) / 2.0f,
                                  target.Y + (target.Height - dh) / 2.0f, dw, dh);
        g.DrawImage(img, dest);
    }

    // Draws an image uniform-fit (Stretch=Uniform) inside the rect.
    Gdiplus::RectF uniform_rect(Gdiplus::Bitmap* img, const RECT& rc) {
        const float iw = static_cast<float>(img->GetWidth());
        const float ih = static_cast<float>(img->GetHeight());
        const float w = static_cast<float>(rc.right - rc.left);
        const float h = static_cast<float>(rc.bottom - rc.top);
        const float scale = std::min(w / iw, h / ih);
        const float dw = iw * scale, dh = ih * scale;
        return Gdiplus::RectF(rc.left + (w - dw) / 2.0f, rc.top + (h - dh) / 2.0f, dw, dh);
    }

    void draw_text(Gdiplus::Graphics& g, const std::wstring& text, Gdiplus::Font* font,
                   const Gdiplus::RectF& rect, const Gdiplus::Color& color,
                   Gdiplus::StringAlignment align = Gdiplus::StringAlignmentNear,
                   bool ellipsis = false, bool wrap = true) {
        if (!font) return;
        Gdiplus::SolidBrush brush(color);
        Gdiplus::StringFormat fmt;
        fmt.SetAlignment(align);
        fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        if (ellipsis) fmt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        if (!wrap) fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        g.DrawString(text.c_str(), -1, font, rect, &fmt, &brush);
    }

    // A Minecraft-launcher green button (the BigGreenButton look):
    // the app's panel image for the state, a soft drop shadow under
    // it (depth 4, 20% - scaled down for small buttons), and a
    // Minecraft Ten label with a hard shadow that grows 1px on
    // hover/press. Used for both Inject and the smaller Choose DLL.
    void draw_mc_button(Gdiplus::Graphics& g, const RECT& rect, const wchar_t* label,
                        Gdiplus::Font* font, Gdiplus::Font* fontHover, bool hover, bool pressed) {
        Gdiplus::Bitmap* img = g_btnImg[0];
        if (pressed && g_btnImg[2]) img = g_btnImg[2];
        else if (hover && g_btnImg[1]) img = g_btnImg[1];
        if (!img) return;

        const Gdiplus::RectF dest = uniform_rect(img, rect);
        const float shadowDepth = (rect.bottom - rect.top) >= 50 ? 4.0f : 2.0f;

        Gdiplus::ColorMatrix shadowMatrix = {
            0, 0, 0, 0, 0,
            0, 0, 0, 0, 0,
            0, 0, 0, 0, 0,
            0, 0, 0, 0.2f, 0,
            0, 0, 0, 0, 1
        };
        Gdiplus::ColorMatrix alphaMatrix = {
            1, 0, 0, 0, 0,
            0, 1, 0, 0, 0,
            0, 0, 1, 0, 0,
            0, 0, 0, g_busy ? 0.5f : 1.0f, 0,
            0, 0, 0, 0, 1
        };

        {
            Gdiplus::ImageAttributes ia;
            ia.SetColorMatrix(&shadowMatrix);
            Gdiplus::RectF shadowDest = dest;
            shadowDest.Y += shadowDepth;
            g.DrawImage(img, shadowDest, 0, 0,
                        static_cast<float>(img->GetWidth()), static_cast<float>(img->GetHeight()),
                        Gdiplus::UnitPixel, &ia);
        }
        {
            Gdiplus::ImageAttributes ia;
            ia.SetColorMatrix(&alphaMatrix);
            g.DrawImage(img, dest, 0, 0,
                        static_cast<float>(img->GetWidth()), static_cast<float>(img->GetHeight()),
                        Gdiplus::UnitPixel, &ia);
        }
        Gdiplus::Font* f = (hover || pressed) ? fontHover : font;
        const float nudge = (rect.bottom - rect.top) >= 50 ? 4.0f : 2.0f;
        const Gdiplus::RectF textRect(dest.X, dest.Y - nudge, dest.Width, dest.Height);
        Gdiplus::RectF shadowRect = textRect;
        shadowRect.Y += 2.0f;
        draw_text(g, label, f, shadowRect, Gdiplus::Color(110, 0, 0, 0), Gdiplus::StringAlignmentCenter, false, false);
        draw_text(g, label, f, textRect,
                  g_busy ? Gdiplus::Color(128, 255, 255, 255) : kTextPrimary,
                  Gdiplus::StringAlignmentCenter, false, false);
    }

    void paint(HDC hdc, const RECT& client) {
        // Double-buffered paint.
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, client.right, client.bottom);
        const HGDIOBJ old = SelectObject(mem, bmp);
        {
            Gdiplus::Graphics g(mem);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

            // Background key art, cover-fit (the page's ImageBrush).
            if (g_bgImg) {
                draw_cover(g, g_bgImg, Gdiplus::RectF(0, 0, static_cast<float>(client.right), static_cast<float>(client.bottom)));
            } else {
                Gdiplus::SolidBrush bg(Gdiplus::Color(255, 0x20, 0x20, 0x20));
                g.FillRectangle(&bg, 0, 0, client.right, client.bottom);
            }

            // Bedrock Edition logo, top center (app caps it at 100px tall).
            if (g_logoImg) {
                const float lw = kLogoH * static_cast<float>(g_logoImg->GetWidth()) / static_cast<float>(g_logoImg->GetHeight());
                const Gdiplus::RectF dest((client.right - lw) / 2.0f, static_cast<float>(kLogoY), lw, static_cast<float>(kLogoH));
                g.DrawImage(g_logoImg, dest);
            }
            // Subtitle under the logo, Minecraft Ten with hard shadow.
            {
                const Gdiplus::RectF rc(0, static_cast<float>(kSubtitleY), static_cast<float>(client.right), 26.0f);
                Gdiplus::RectF sh = rc;
                sh.Y += 2.0f;
                draw_text(g, L"INJECTOR", g_fontMcTenSub, sh, Gdiplus::Color(110, 0, 0, 0), Gdiplus::StringAlignmentCenter, false, false);
                draw_text(g, L"INJECTOR", g_fontMcTenSub, rc, kTextPrimary, Gdiplus::StringAlignmentCenter, false, false);
            }

            // DLL panel: translucent dark, game-menu style, so the
            // key art shows through; bedrock block icon on the left
            // like the launcher's installation selector (dimmed
            // while nothing is chosen).
            {
                Gdiplus::SolidBrush fill(Gdiplus::Color(165, 0, 0, 0));
                g.FillRectangle(&fill, kPanelRect.left, kPanelRect.top,
                                kPanelRect.right - kPanelRect.left, kPanelRect.bottom - kPanelRect.top);
                Gdiplus::Pen edge(Gdiplus::Color(200, 0x5C, 0x5C, 0x5C), 1.0f);
                g.DrawRectangle(&edge, kPanelRect.left, kPanelRect.top,
                                kPanelRect.right - kPanelRect.left - 1, kPanelRect.bottom - kPanelRect.top - 1);

                if (g_iconImg) {
                    const Gdiplus::RectF iconRect(48.0f, 116.0f, 48.0f, 48.0f);
                    if (g_selectedDll.empty()) {
                        Gdiplus::ColorMatrix dim = {
                            1, 0, 0, 0, 0,
                            0, 1, 0, 0, 0,
                            0, 0, 1, 0, 0,
                            0, 0, 0, 0.45f, 0,
                            0, 0, 0, 0, 1
                        };
                        Gdiplus::ImageAttributes ia;
                        ia.SetColorMatrix(&dim);
                        g.DrawImage(g_iconImg, iconRect, 0, 0,
                                    static_cast<float>(g_iconImg->GetWidth()),
                                    static_cast<float>(g_iconImg->GetHeight()),
                                    Gdiplus::UnitPixel, &ia);
                    } else {
                        g.DrawImage(g_iconImg, iconRect);
                    }
                }

                draw_text(g, L"Client DLL", g_fontBody,
                          Gdiplus::RectF(112.0f, 98.0f, 238.0f, 18.0f), kTextSecondary);
                draw_text(g, g_dllNameText, g_fontName,
                          Gdiplus::RectF(112.0f, 116.0f, 238.0f, 28.0f), kTextPrimary,
                          Gdiplus::StringAlignmentNear, true, false);
                draw_text(g, g_dllPathText, g_fontSmall,
                          Gdiplus::RectF(112.0f, 150.0f, 402.0f, 18.0f), kTextTertiary,
                          Gdiplus::StringAlignmentNear, true, false);
            }
            draw_mc_button(g, kPickRect, L"Choose DLL...", g_fontPick, g_fontPickHover, g_hoverPick, g_pressPick);

            // Status line under the panel, centered over the art
            // with a hard shadow for legibility.
            {
                const Gdiplus::RectF rc(30.0f, 200.0f, 500.0f, 32.0f);
                Gdiplus::RectF sh = rc;
                sh.Y += 1.0f;
                draw_text(g, g_statusText, g_fontSmall, sh, Gdiplus::Color(170, 0, 0, 0), Gdiplus::StringAlignmentCenter);
                draw_text(g, g_statusText, g_fontSmall, rc, kTextSecondary, Gdiplus::StringAlignmentCenter);
            }

            // Bottom bar (#262626), like the Play page's action strip.
            {
                Gdiplus::SolidBrush bar(kPanel);
                g.FillRectangle(&bar, 0, kBarY, client.right, client.bottom - kBarY);
            }
            // Game state on the left of the bar.
            draw_text(g, g_gameStateText, g_fontSmall,
                      Gdiplus::RectF(14.0f, static_cast<float>(kBarY), 150.0f, 52.0f), kTextPrimary);

            draw_mc_button(g, kInjectRect, L"Inject", g_fontBtn, g_fontBtnHover, g_hoverInject, g_pressInject);

            // Close button floating over the key art, top-right -
            // the borderless window's only chrome. Translucent dark
            // normally, Windows-red on hover.
            {
                const Gdiplus::RectF rc(static_cast<float>(kCloseRect.left), static_cast<float>(kCloseRect.top),
                                        static_cast<float>(kCloseRect.right - kCloseRect.left),
                                        static_cast<float>(kCloseRect.bottom - kCloseRect.top));
                Gdiplus::Color fillColor(140, 0, 0, 0);
                if (g_pressClose) fillColor = Gdiplus::Color(220, 150, 30, 20);
                else if (g_hoverClose) fillColor = Gdiplus::Color(220, 196, 43, 28);
                Gdiplus::SolidBrush fill(fillColor);
                g.FillRectangle(&fill, rc);
                Gdiplus::Pen xPen(Gdiplus::Color(255, 255, 255, 255), 2.0f);
                const float x0 = rc.X + 10.0f, y0 = rc.Y + 10.0f;
                const float x1 = rc.X + rc.Width - 10.0f, y1 = rc.Y + rc.Height - 10.0f;
                g.DrawLine(&xPen, x0, y0, x1, y1);
                g.DrawLine(&xPen, x1, y0, x0, y1);
            }
            // Hairline edge so the borderless window reads as a
            // window against the desktop.
            {
                Gdiplus::Pen edge(Gdiplus::Color(160, 0x5C, 0x5C, 0x5C), 1.0f);
                g.DrawRectangle(&edge, 0, 0, client.right - 1, client.bottom - 1);
            }
        }
        BitBlt(hdc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
    }

    bool hit(const RECT& rc, int x, int y) {
        return x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom;
    }

    LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
        switch (msg) {
        case WM_CREATE:
            g_hwnd = hwnd;
            load_assets();
            g_statusText = L"Choose a DLL, then press Inject.";
            refresh_game_state();
            SetTimer(hwnd, 1, 3000, nullptr); // game-state refresh
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            RECT client;
            GetClientRect(hwnd, &client);
            paint(dc, client);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_TIMER:
            if (wparam == 1 && !g_busy) refresh_game_state();
            return 0;
        case WM_NCHITTEST: {
            // Borderless window: everything that is not a button is
            // caption, so the window drags by its background/art.
            POINT pt{ static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam)) };
            ScreenToClient(hwnd, &pt);
            if (hit(kInjectRect, pt.x, pt.y) || hit(kPickRect, pt.x, pt.y) || hit(kCloseRect, pt.x, pt.y)) {
                return HTCLIENT;
            }
            return HTCAPTION;
        }
        case WM_MOUSEMOVE: {
            const int x = static_cast<short>(LOWORD(lparam));
            const int y = static_cast<short>(HIWORD(lparam));
            const bool hi = !g_busy && hit(kInjectRect, x, y);
            const bool hp = !g_busy && hit(kPickRect, x, y);
            const bool hc = hit(kCloseRect, x, y);
            if (hi != g_hoverInject || hp != g_hoverPick || hc != g_hoverClose) {
                g_hoverInject = hi;
                g_hoverPick = hp;
                g_hoverClose = hc;
                repaint();
            }
            return 0;
        }
        case WM_SETCURSOR: {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            if (hit(kCloseRect, pt.x, pt.y)
                || (!g_busy && (hit(kInjectRect, pt.x, pt.y) || hit(kPickRect, pt.x, pt.y)))) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        }
        case WM_LBUTTONDOWN: {
            const int x = static_cast<short>(LOWORD(lparam));
            const int y = static_cast<short>(HIWORD(lparam));
            if (hit(kCloseRect, x, y)) { g_pressClose = true; SetCapture(hwnd); repaint(); return 0; }
            if (g_busy) return 0;
            if (hit(kInjectRect, x, y)) { g_pressInject = true; SetCapture(hwnd); repaint(); }
            else if (hit(kPickRect, x, y)) { g_pressPick = true; SetCapture(hwnd); repaint(); }
            return 0;
        }
        case WM_LBUTTONUP: {
            const int x = static_cast<short>(LOWORD(lparam));
            const int y = static_cast<short>(HIWORD(lparam));
            const bool fireClose = g_pressClose && hit(kCloseRect, x, y);
            const bool fireInject = g_pressInject && hit(kInjectRect, x, y);
            const bool firePick = g_pressPick && hit(kPickRect, x, y);
            g_pressInject = false;
            g_pressPick = false;
            g_pressClose = false;
            ReleaseCapture();
            repaint();
            if (fireClose) { DestroyWindow(hwnd); return 0; }
            if (fireInject) do_inject();
            else if (firePick) pick_dll();
            return 0;
        }
        case WM_CAPTURECHANGED:
            if (g_pressInject || g_pressPick || g_pressClose) {
                g_pressInject = false;
                g_pressPick = false;
                g_pressClose = false;
                repaint();
            }
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    Gdiplus::GdiplusStartupInput gdiplusInput;
    ULONG_PTR gdiplusToken = 0;
    Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusInput, nullptr);

    WNDCLASSW wc{};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = instance;
    wc.lpszClassName = L"BedrockInjectorWindow";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APPICON));
    RegisterClassW(&wc);

    // Borderless: no title bar, no minimize/maximize/close chrome -
    // the painted close button in the corner is the only chrome.
    const DWORD style = WS_POPUP;
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Bedrock Injector", style,
                                CW_USEDEFAULT, CW_USEDEFAULT,
                                kClientW, kClientH,
                                nullptr, nullptr, instance, nullptr);
    if (!hwnd) {
        Gdiplus::GdiplusShutdown(gdiplusToken);
        return 1;
    }

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    delete g_bgImg;
    delete g_logoImg;
    delete g_iconImg;
    for (auto*& b : g_btnImg) delete b;
    delete g_fontBtn;
    delete g_fontBtnHover;
    delete g_fontPick;
    delete g_fontPickHover;
    delete g_fontMcTenSub;
    delete g_fontName;
    delete g_fontBody;
    delete g_fontSmall;
    Gdiplus::GdiplusShutdown(gdiplusToken);
    return 0;
}
