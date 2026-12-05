#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <optional>
#include <string>

#include "gui/Ui.h"
#include "LauncherSettings.h"

namespace {

static inline bool insideRect(float mx, float my, float x, float y, float w, float h) {
    return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

static inline float measureTextW(const sf::Font& font, const std::string& str,
                                 unsigned int size, bool bold) {
    sf::Text t(font, str, size);
    if (bold) t.setStyle(sf::Text::Bold);
    return t.getLocalBounds().size.x + t.getLocalBounds().position.x;
}

static inline void drawTextLeft(sf::RenderTarget& target, const sf::Font& font,
                                const std::string& str, unsigned int size,
                                sf::Color color, float x, float y, bool bold = false) {
    sf::Text t(font, str, size);
    if (bold) t.setStyle(sf::Text::Bold);
    t.setFillColor(color);
    t.setPosition({x, y});
    target.draw(t);
}

static inline void drawTextCenter(sf::RenderTarget& target, const sf::Font& font,
                                  const std::string& str, unsigned int size,
                                  sf::Color color, float cx, float y, bool bold = false) {
    sf::Text t(font, str, size);
    if (bold) t.setStyle(sf::Text::Bold);
    t.setFillColor(color);
    sf::FloatRect b = t.getLocalBounds();
    t.setPosition({cx - (b.position.x + b.size.x * 0.5f), y});
    target.draw(t);
}

static inline void drawCornerAccents(sf::RenderTarget& target,
                                     float x, float y, float w, float h,
                                     sf::Color color, float len = 14.f, float thk = 3.f) {
    sf::RectangleShape c1({len, thk}); c1.setPosition({x - 1.f, y - 1.f}); c1.setFillColor(color); target.draw(c1);
    sf::RectangleShape c2({thk, len}); c2.setPosition({x - 1.f, y - 1.f}); c2.setFillColor(color); target.draw(c2);
    sf::RectangleShape c3({len, thk}); c3.setPosition({x + w - len + 1.f, y - 1.f}); c3.setFillColor(color); target.draw(c3);
    sf::RectangleShape c4({thk, len}); c4.setPosition({x + w - thk + 1.f, y - 1.f}); c4.setFillColor(color); target.draw(c4);
    sf::RectangleShape c5({len, thk}); c5.setPosition({x - 1.f, y + h - thk + 1.f}); c5.setFillColor(color); target.draw(c5);
    sf::RectangleShape c6({thk, len}); c6.setPosition({x - 1.f, y + h - len + 1.f}); c6.setFillColor(color); target.draw(c6);
    sf::RectangleShape c7({len, thk}); c7.setPosition({x + w - len + 1.f, y + h - thk + 1.f}); c7.setFillColor(color); target.draw(c7);
    sf::RectangleShape c8({thk, len}); c8.setPosition({x + w - thk + 1.f, y + h - len + 1.f}); c8.setFillColor(color); target.draw(c8);
}

static inline void drawPadlockIcon(sf::RenderTarget& target, float cx, float cy,
                                   sf::Color color, bool unlocked) {
    // Shackle
    float shackleW = 24.f;
    float shackleH = 20.f;
    float shackleX = cx - shackleW * 0.5f + (unlocked ? 10.f : 0.f);
    float shackleY = cy - 26.f;

    sf::RectangleShape topBar({shackleW, 4.f});
    topBar.setPosition({shackleX, shackleY});
    topBar.setFillColor(color);
    target.draw(topBar);

    sf::RectangleShape leftLeg({4.f, shackleH});
    leftLeg.setPosition({shackleX, shackleY});
    leftLeg.setFillColor(color);
    target.draw(leftLeg);

    if (!unlocked) {
        sf::RectangleShape rightLeg({4.f, shackleH});
        rightLeg.setPosition({shackleX + shackleW - 4.f, shackleY});
        rightLeg.setFillColor(color);
        target.draw(rightLeg);
    } else {
        sf::RectangleShape rightLeg({4.f, 10.f});
        rightLeg.setPosition({shackleX + shackleW - 4.f, shackleY});
        rightLeg.setFillColor(color);
        target.draw(rightLeg);
    }

    // Lock body
    sf::RectangleShape body({40.f, 30.f});
    body.setPosition({cx - 20.f, cy - 8.f});
    body.setFillColor(sf::Color(color.r, color.g, color.b, 35));
    body.setOutlineColor(color);
    body.setOutlineThickness(2.5f);
    target.draw(body);

    // Keyhole
    sf::CircleShape hole(3.5f);
    hole.setPosition({cx - 3.5f, cy + 1.f});
    hole.setFillColor(color);
    target.draw(hole);

    sf::RectangleShape slot({3.f, 8.f});
    slot.setPosition({cx - 1.5f, cy + 6.f});
    slot.setFillColor(color);
    target.draw(slot);
}

static inline void drawSettingsSlidersIcon(sf::RenderTarget& target,
                                           float x, float y, float w, float h,
                                           sf::Color color) {
    const float padX = 9.f;
    const float lineW = w - padX * 2.f;
    const float ys[3] = { y + h * 0.28f, y + h * 0.50f, y + h * 0.72f };
    const float knobs[3] = { 0.30f, 0.70f, 0.45f };

    for (int i = 0; i < 3; ++i) {
        sf::RectangleShape bar({lineW, 2.f});
        bar.setPosition({x + padX, ys[i] - 1.f});
        bar.setFillColor(color);
        target.draw(bar);

        sf::RectangleShape knob({5.f, 8.f});
        knob.setPosition({x + padX + lineW * knobs[i] - 2.5f, ys[i] - 4.f});
        knob.setFillColor(color);
        target.draw(knob);
    }
}

// Stretch-fill fullscreen view: maps the logical canvas across the full window
// viewport (0,0 to 1,1) with zero black bars on any monitor aspect ratio.
static inline sf::View makeLetterboxView(float logicalW, float logicalH,
                                         unsigned int /*winW*/, unsigned int /*winH*/) {
    sf::View view(sf::FloatRect({0.f, 0.f}, {logicalW, logicalH}));
    view.setViewport(sf::FloatRect({0.f, 0.f}, {1.f, 1.f}));
    return view;
}

} // namespace

int main() {
    namespace Ui = VaultHeist::Ui;

    const unsigned int W = VaultHeist::SCREEN_WIDTH;
    const unsigned int H = VaultHeist::SCREEN_HEIGHT;

    const VaultLauncher::LauncherPaths paths = VaultLauncher::resolvePaths();
    int volumePct = VaultLauncher::loadVolumeSetting(paths.settingsFile, 35);

    const sf::VideoMode desktopMode = sf::VideoMode::getDesktopMode();
    sf::RenderWindow window(desktopMode, "Vault Heist: Launcher",
                            sf::Style::None, sf::State::Windowed);
    window.setPosition({0, 0});
    sf::View logicalView = makeLetterboxView(static_cast<float>(W), static_cast<float>(H),
                                             window.getSize().x, window.getSize().y);
    window.setView(logicalView);
    window.setFramerateLimit(60);

    // Fonts (same files as Vault_Heist)
    sf::Font bodyFont;
    bool bodyFontLoaded = bodyFont.openFromFile(VaultLauncher::findAssetPath(paths, "assets/fonts/arial.ttf")) ||
                          bodyFont.openFromFile("C:/Windows/Fonts/arial.ttf");
    if (!bodyFontLoaded) {
        std::cerr << "Warning: Could not load arial.ttf\n";
    }

    sf::Font monoFont;
    bool monoFontLoaded = monoFont.openFromFile(VaultLauncher::findAssetPath(paths, "assets/fonts/Orbitron-Medium.ttf")) ||
                          monoFont.openFromFile("C:/Windows/Fonts/consola.ttf") ||
                          monoFont.openFromFile("C:/Windows/Fonts/cour.ttf");
    const sf::Font& menuFont = monoFontLoaded ? monoFont : bodyFont;

    // Background image (exact same vault_door_bg.png as Vault_Heist main menu)
    sf::Texture vaultBgTex;
    bool vaultBgLoaded = vaultBgTex.loadFromFile(VaultLauncher::findAssetPath(paths, "assets/images/vault_door_bg.png"));
    if (vaultBgLoaded) vaultBgTex.setSmooth(true);
    std::optional<sf::Sprite> vaultBgSprite;
    if (vaultBgLoaded) {
        vaultBgSprite.emplace(vaultBgTex);
        sf::Vector2u sz = vaultBgTex.getSize();
        if (sz.x > 0 && sz.y > 0) {
            vaultBgSprite->setScale({
                static_cast<float>(W) / static_cast<float>(sz.x),
                static_cast<float>(H) / static_cast<float>(sz.y)
            });
        }
    }

    // Audio (exact same files as Vault_Heist main menu)
    sf::SoundBuffer menuClickBuf, unlockBuf, errorBuf, escBuf, launchBuf;
    bool menuClickLoaded = menuClickBuf.loadFromFile(VaultLauncher::findAssetPath(paths, "assets/sounds/click_hover_sound_for_main_menu.mp3"));
    bool unlockLoaded    = unlockBuf.loadFromFile(VaultLauncher::findAssetPath(paths, "assets/sounds/unlock_levels.mp3"));
    bool errorLoaded     = errorBuf.loadFromFile(VaultLauncher::findAssetPath(paths, "assets/sounds/Wrong_error-action.wav"));
    bool escLoaded       = escBuf.loadFromFile(VaultLauncher::findAssetPath(paths, "assets/sounds/ESC.mp3"));
    bool launchLoaded    = launchBuf.loadFromFile(VaultLauncher::findAssetPath(paths, "assets/sounds/starting_new_mission.wav"));

    std::optional<sf::Sound> menuClickSnd, unlockSnd, errorSnd, escSnd, launchSnd;
    if (menuClickLoaded) menuClickSnd.emplace(menuClickBuf);
    if (unlockLoaded)    unlockSnd.emplace(unlockBuf);
    if (errorLoaded)     errorSnd.emplace(errorBuf);
    if (escLoaded)       escSnd.emplace(escBuf);
    if (launchLoaded)    launchSnd.emplace(launchBuf);

    sf::Music bgm;
    bool bgmLoaded = bgm.openFromFile(VaultLauncher::findAssetPath(paths, "assets/sounds/BGM.MP3")) ||
                     bgm.openFromFile(VaultLauncher::findAssetPath(paths, "assets/sounds/BGM.mp3"));

    auto applyAudioVolume = [&](int vol) {
        float fv = static_cast<float>(VaultLauncher::clampInt(vol, 0, 100));
        if (bgmLoaded) bgm.setVolume(fv);
        if (menuClickSnd.has_value()) menuClickSnd->setVolume(fv);
        if (unlockSnd.has_value())    unlockSnd->setVolume(fv);
        if (errorSnd.has_value())     errorSnd->setVolume(fv);
        if (escSnd.has_value())       escSnd->setVolume(fv);
        if (launchSnd.has_value())    launchSnd->setVolume(fv);
    };

    auto playSfx = [&](std::optional<sf::Sound>& snd) {
        if (volumePct > 0 && snd.has_value()) {
            snd->play();
        }
    };

    applyAudioVolume(volumePct);
    if (bgmLoaded) {
        bgm.setLooping(true);
        bgm.play();
    }

    // Screen state constants (no enums per course rules)
    static const int LAUNCHER_SCREEN_SPLASH = 0;
    static const int LAUNCHER_SCREEN_CARDS  = 1;

    // Session state (no globals)
    int currentScreen = LAUNCHER_SCREEN_SPLASH;
    float splashTimer = 0.0f;

    bool d2Unlocked = false;
    bool demoPromptOpen = false;
    char demoPasswordBuf[33];
    demoPasswordBuf[0] = '\0';
    int demoPasswordLen = 0;

    bool settingsOpen = false;
    bool draggingSlider = false;

    std::string statusMsg = "Select a deliverable to launch.";
    sf::Color statusColor = Ui::textMuted();

    int hoveredTarget = -1; // 0 = card1, 1 = card2, 2 = settings btn
    VaultLauncher::ChildProcess activeChild;

    sf::Clock animClock;
    sf::Clock frameClock;

    // Layout geometry (logical 1600 x 900)
    const float cardW = 540.f;
    const float cardH = 420.f;
    const float cardGap = 64.f;
    const float card1X = (static_cast<float>(W) - (cardW * 2.f + cardGap)) * 0.5f;
    const float card2X = card1X + cardW + cardGap;
    const float cardY  = 265.f;

    const float settingsBtnW = 42.f;
    const float settingsBtnH = 38.f;
    const float settingsBtnX = static_cast<float>(W) - 42.f - settingsBtnW;
    const float settingsBtnY = 28.f;

    const float settingsPopW = 320.f;
    const float settingsPopH = 104.f;
    const float settingsPopX = static_cast<float>(W) - 42.f - settingsPopW;
    const float settingsPopY = settingsBtnY + settingsBtnH + 10.f;

    const float sliderX = settingsPopX + 22.f;
    const float sliderY = settingsPopY + 62.f;
    const float sliderW = settingsPopW - 44.f;
    const float sliderH = 10.f;

    // Demo password modal geometry (matching Vault_Heist run_render.inc)
    const float modalW = 460.f;
    const float modalH = 210.f;
    const float modalX = (static_cast<float>(W) - modalW) * 0.5f;
    const float modalY = (static_cast<float>(H) - modalH) * 0.5f;

    // Shared splash / loading animation renderer (used both at startup and to bridge
    // the OS/SFML startup gap while launching a child deliverable).
    auto renderLoadingSplash = [&](float timerSec, const char* subtitle,
                                   const char* footerText, bool loopProgress) {
        window.clear(sf::Color::Black);
        window.setView(logicalView);
        {
            sf::RectangleShape canvasBg({static_cast<float>(W), static_cast<float>(H)});
            canvasBg.setPosition({0.f, 0.f});
            canvasBg.setFillColor(Ui::bgNavy());
            window.draw(canvasBg);
        }
        if (vaultBgSprite.has_value()) {
            window.draw(*vaultBgSprite);
        }

        const sf::Color splashBright(0, 255, 65);
        const float cx = static_cast<float>(W) * 0.5f;

        const float w1 = measureTextW(menuFont, "VAULT ", 56, true);
        const float w2 = measureTextW(menuFont, "HEIST", 56, true);
        const float startX = cx - (w1 + w2) * 0.5f;

        drawTextLeft(window, menuFont, "VAULT ", 56, splashBright, startX, 326.f, true);
        drawTextLeft(window, menuFont, "HEIST", 56, sf::Color::White, startX + w1, 326.f, true);

        drawTextCenter(window, menuFont, subtitle, 18,
                       sf::Color(255, 210, 40), cx, 396.f, false);

        const float barW = 400.f;
        const float barH = 10.f;
        const float barX = cx - barW * 0.5f;
        const float barY = 442.f;

        sf::RectangleShape pTrack({barW, barH});
        pTrack.setPosition({barX, barY});
        pTrack.setFillColor(sf::Color(12, 26, 15));
        pTrack.setOutlineColor(sf::Color(0, 255, 65, 100));
        pTrack.setOutlineThickness(1.f);
        window.draw(pTrack);

        if (loopProgress) {
            // Smooth continuous sweeping progress bar so animation never freezes
            const float cycle = std::fmod(timerSec, 1.35f) / 1.35f;
            const float segW = barW * 0.38f;
            const float pos = cycle * (barW + segW) - segW;
            const float visLeft = VaultLauncher::maxFloat(0.f, pos);
            const float visRight = VaultLauncher::minFloat(barW, pos + segW);
            if (visRight > visLeft) {
                sf::RectangleShape pFill({visRight - visLeft, barH});
                pFill.setPosition({barX + visLeft, barY});
                pFill.setFillColor(splashBright);
                window.draw(pFill);
            }
        } else {
            const float prog = VaultLauncher::minFloat(1.0f, timerSec / 3.2f);
            if (prog > 0.0f) {
                sf::RectangleShape pFill({barW * prog, barH});
                pFill.setPosition({barX, barY});
                pFill.setFillColor(splashBright);
                window.draw(pFill);
            }
        }

        const char* splashMsgs[4] = {
            "Cracking security protocols...",
            "Decrypting vault blueprints...",
            "Bypassing biometric locks...",
            "Initializing heist terminal..."
        };
        int msgIdx = static_cast<int>(timerSec / 0.65f) % 4;
        if (msgIdx < 0) msgIdx = 0;

        drawTextCenter(window, menuFont, splashMsgs[msgIdx], 15, sf::Color::White, cx, 474.f, false);
        drawTextCenter(window, menuFont, footerText, 14, sf::Color::White, cx, 780.f, false);

        window.display();
    };

    // Cosmetic "same-screen" launch illusion (NOT real window-sharing or a true binary merge):
    // Spawns the chosen deliverable in the background while keeping the launcher's looping
    // loading animation visible for a short grace period (~1.6s) until the child window is
    // ready and positioned, then hides the launcher window so there is no black flash.
    auto launchDeliverable = [&](const char* exeName, const char* label) {
        const VaultLauncher::WindowPlacement placement =
            VaultLauncher::captureWindowPlacement(window.getNativeHandle());

        bool pausedBgm = false;
        if (bgmLoaded && bgm.getStatus() == sf::SoundSource::Status::Playing) {
            bgm.pause();
            pausedBgm = true;
        }

        playSfx(launchSnd);

        std::string err;
        if (VaultLauncher::launchSiblingExe(paths, exeName, placement, activeChild, err, "--skip-splash")) {
            // Bridge the OS/SFML child-startup gap with the looping loading animation
            sf::Clock loadClock;
            const float minGraceSec = 1.6f;
            const float maxGraceSec = 2.5f;
            bool childPositioned = false;
            bool childExited = false;

            while (window.isOpen()) {
                while (const auto ev = window.pollEvent()) {
                    if (ev->is<sf::Event::Closed>()) {
                        window.close();
                    }
                }
                const float elapsed = loadClock.getElapsedTime().asSeconds();
                renderLoadingSplash(elapsed, label, "Deploying deliverable...", true);

                if (!childPositioned) {
                    childPositioned = VaultLauncher::tryPositionChildWindow(activeChild, placement, childExited);
                } else {
                    // Check if child exited early during the grace window
                    if (!VaultLauncher::isChildRunning(activeChild)) {
                        childExited = true;
                    }
                }

                if (childExited) break;
                if (elapsed >= minGraceSec && (childPositioned || elapsed >= maxGraceSec)) {
                    // Ensure the child window is snapped & foregrounded right before hiding launcher
                    VaultLauncher::tryPositionChildWindow(activeChild, placement, childExited);
                    break;
                }
            }

            if (!childExited) {
                window.setVisible(false);
                VaultLauncher::waitForChildExit(activeChild);
            }

            // Restore launcher window back on the two-card screen at exact fullscreen placement
            if (window.isOpen()) {
                window.setVisible(true);
                VaultLauncher::restoreWindowForeground(window.getNativeHandle(), placement);
                window.requestFocus();

                // Drain any stale events queued while hidden and reset frame delta
                while (window.pollEvent()) {}
                frameClock.restart();
                draggingSlider = false;
                hoveredTarget = -1;
            }

            if (pausedBgm && bgmLoaded) {
                bgm.play();
            }
            statusMsg = std::string("Returned from ") + label + ".";
            statusColor = Ui::green();
        } else {
            window.setVisible(true);
            VaultLauncher::restoreWindowForeground(window.getNativeHandle(), placement);
            if (pausedBgm && bgmLoaded) {
                bgm.play();
            }
            playSfx(errorSnd);
            statusMsg = err;
            statusColor = Ui::red();
        }
    };

    auto submitDemoPassword = [&]() {
        // Exact demo-unlock password check copied from Vault_Heist (src/run/run_setup.inc)
        if (std::strcmp(demoPasswordBuf, "lambda@fadi") == 0) {
            d2Unlocked = true;
            demoPromptOpen = false;
            demoPasswordLen = 0;
            demoPasswordBuf[0] = '\0';
            playSfx(unlockSnd);
            launchDeliverable("VaultHeist_EscapeNetwork.exe", "Deliverable 2: The Escape Network");
        } else {
            playSfx(errorSnd);
            statusMsg = "Wrong password";
            statusColor = Ui::red();
            demoPromptOpen = false;
            demoPasswordLen = 0;
            demoPasswordBuf[0] = '\0';
        }
    };

    auto updateSliderFromX = [&](float mx) {
        float t = (mx - sliderX) / sliderW;
        t = VaultLauncher::clampFloat(t, 0.f, 1.f);
        int newVol = VaultLauncher::clampInt(static_cast<int>(t * 100.f + 0.5f), 0, 100);
        if (newVol != volumePct) {
            volumePct = newVol;
            applyAudioVolume(volumePct);
            VaultLauncher::saveVolumeSetting(paths.settingsFile, volumePct);
        }
    };

    while (window.isOpen()) {
        float dt = frameClock.restart().asSeconds();
        if (dt > 0.1f) dt = 0.1f;

        if (currentScreen == LAUNCHER_SCREEN_SPLASH) {
            splashTimer += dt;
            if (splashTimer >= 3.5f) {
                currentScreen = LAUNCHER_SCREEN_CARDS;
            }
        }

        while (const auto ev = window.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window.close();
            } else if (currentScreen == LAUNCHER_SCREEN_SPLASH) {
                if (ev->is<sf::Event::KeyPressed>() || ev->is<sf::Event::MouseButtonPressed>()) {
                    currentScreen = LAUNCHER_SCREEN_CARDS;
                }
            } else if (const auto* te = ev->getIf<sf::Event::TextEntered>()) {
                if (demoPromptOpen) {
                    std::uint32_t uc = te->unicode;
                    if (uc == 8) {
                        if (demoPasswordLen > 0) {
                            --demoPasswordLen;
                            demoPasswordBuf[demoPasswordLen] = '\0';
                        }
                    } else if (uc >= 32 && uc < 127) {
                        if (demoPasswordLen < 32) {
                            demoPasswordBuf[demoPasswordLen++] = static_cast<char>(uc);
                            demoPasswordBuf[demoPasswordLen] = '\0';
                        }
                    }
                }
            } else if (const auto* kp = ev->getIf<sf::Event::KeyPressed>()) {
                if (kp->code == sf::Keyboard::Key::Escape) {
                    if (demoPromptOpen) {
                        demoPromptOpen = false;
                        demoPasswordLen = 0;
                        demoPasswordBuf[0] = '\0';
                        playSfx(escSnd);
                    } else if (settingsOpen) {
                        settingsOpen = false;
                        draggingSlider = false;
                        playSfx(escSnd);
                    } else {
                        playSfx(escSnd);
                        window.close();
                    }
                } else if (kp->code == sf::Keyboard::Key::Enter) {
                    if (demoPromptOpen) {
                        submitDemoPassword();
                    }
                }
            } else if (const auto* mr = ev->getIf<sf::Event::MouseButtonReleased>()) {
                if (mr->button == sf::Mouse::Button::Left) {
                    draggingSlider = false;
                }
            } else if (const auto* mp = ev->getIf<sf::Event::MouseButtonPressed>()) {
                if (mp->button == sf::Mouse::Button::Left) {
                    sf::Vector2f pos = window.mapPixelToCoords(mp->position, logicalView);
                    float mx = pos.x;
                    float my = pos.y;

                    if (demoPromptOpen) {
                        // Submit button
                        if (insideRect(mx, my, modalX + 36.f, modalY + 148.f, 180.f, 38.f)) {
                            submitDemoPassword();
                        }
                        // Cancel button
                        else if (insideRect(mx, my, modalX + modalW - 216.f, modalY + 148.f, 180.f, 38.f)) {
                            demoPromptOpen = false;
                            demoPasswordLen = 0;
                            demoPasswordBuf[0] = '\0';
                            playSfx(escSnd);
                        }
                        // Click outside modal closes it
                        else if (!insideRect(mx, my, modalX, modalY, modalW, modalH)) {
                            demoPromptOpen = false;
                            demoPasswordLen = 0;
                            demoPasswordBuf[0] = '\0';
                            playSfx(escSnd);
                        }
                    } else {
                        // Settings icon button
                        if (insideRect(mx, my, settingsBtnX, settingsBtnY, settingsBtnW, settingsBtnH)) {
                            settingsOpen = !settingsOpen;
                            draggingSlider = false;
                            playSfx(menuClickSnd);
                        }
                        // Inside settings popover
                        else if (settingsOpen && insideRect(mx, my, settingsPopX, settingsPopY, settingsPopW, settingsPopH)) {
                            if (insideRect(mx, my, sliderX - 10.f, sliderY - 14.f, sliderW + 20.f, sliderH + 28.f)) {
                                draggingSlider = true;
                                updateSliderFromX(mx);
                            }
                        } else {
                            if (settingsOpen) {
                                settingsOpen = false;
                                draggingSlider = false;
                            }

                            // Card 1: Deliverable 1 (always unlocked)
                            if (insideRect(mx, my, card1X, cardY, cardW, cardH)) {
                                launchDeliverable("Vault_Heist.exe", "Deliverable 1: The Living Vault");
                            }
                            // Card 2: Deliverable 2 (locked until demo password entered)
                            else if (insideRect(mx, my, card2X, cardY, cardW, cardH)) {
                                if (d2Unlocked) {
                                    launchDeliverable("VaultHeist_EscapeNetwork.exe", "Deliverable 2: The Escape Network");
                                } else {
                                    demoPromptOpen = true;
                                    demoPasswordLen = 0;
                                    demoPasswordBuf[0] = '\0';
                                    playSfx(menuClickSnd);
                                }
                            }
                        }
                    }
                }
            }
        }

        // --- RENDER SPLASH SCREEN (shown once at startup; exact visual pattern from D1 SCREEN_SPLASH) ---
        if (currentScreen == LAUNCHER_SCREEN_SPLASH) {
            renderLoadingSplash(splashTimer, "THE LIVING VAULT", "[Press any key or click to skip]", false);
            continue;
        }

        // Track mouse position in logical coordinates
        sf::Vector2f mousePos = window.mapPixelToCoords(sf::Mouse::getPosition(window), logicalView);
        float mx = mousePos.x;
        float my = mousePos.y;

        if (draggingSlider && settingsOpen && !demoPromptOpen) {
            updateSliderFromX(mx);
        }

        // Hover tracking (disabled behind modal)
        int curHover = -1;
        if (!demoPromptOpen) {
            if (insideRect(mx, my, settingsBtnX, settingsBtnY, settingsBtnW, settingsBtnH)) {
                curHover = 2;
            } else if (!(settingsOpen && insideRect(mx, my, settingsPopX, settingsPopY, settingsPopW, settingsPopH))) {
                if (insideRect(mx, my, card1X, cardY, cardW, cardH)) curHover = 0;
                else if (insideRect(mx, my, card2X, cardY, cardW, cardH)) curHover = 1;
            }
        }
        if (curHover != hoveredTarget) {
            if (curHover != -1) playSfx(menuClickSnd);
            hoveredTarget = curHover;
        }

        // --- RENDER ---
        window.clear(sf::Color::Black);
        window.setView(logicalView);
        {
            sf::RectangleShape canvasBg({static_cast<float>(W), static_cast<float>(H)});
            canvasBg.setPosition({0.f, 0.f});
            canvasBg.setFillColor(Ui::bgNavy());
            window.draw(canvasBg);
        }

        if (vaultBgSprite.has_value()) {
            window.draw(*vaultBgSprite);
        }

        // Subtle dark scrim so cards and text remain crisp over vault_door_bg.png
        sf::RectangleShape bgScrim({static_cast<float>(W), static_cast<float>(H)});
        bgScrim.setFillColor(sf::Color(4, 10, 8, 130));
        window.draw(bgScrim);

        // Outer matrix-green frame (exact match to Vault_Heist main menu)
        sf::RectangleShape screenBorder({static_cast<float>(W) - 32.f, static_cast<float>(H) - 32.f});
        screenBorder.setPosition({16.f, 16.f});
        screenBorder.setFillColor(sf::Color::Transparent);
        screenBorder.setOutlineColor(sf::Color(Ui::green().r, Ui::green().g, Ui::green().b, 110));
        screenBorder.setOutlineThickness(1.f);
        window.draw(screenBorder);

        // Header: "VAULT" (green) + "HEIST" (white) + accent line + gold subtitle
        const float titleX = 76.f;
        const float titleY = 58.f;
        const float vaultAdv = measureTextW(menuFont, "VAULT ", 56, true);
        drawTextLeft(window, menuFont, "VAULT", 56, Ui::green(), titleX, titleY, true);
        drawTextLeft(window, menuFont, "HEIST", 56, sf::Color::White, titleX + vaultAdv, titleY, true);

        sf::RectangleShape titleLine({520.f, 1.5f});
        titleLine.setPosition({titleX, titleY + 74.f});
        titleLine.setFillColor(sf::Color(Ui::green().r, Ui::green().g, Ui::green().b, 160));
        window.draw(titleLine);

        drawTextLeft(window, menuFont, "BREAK  IN   .   TAKE  CONTROL   .   GET  OUT", 15,
                     Ui::gold(), titleX, titleY + 86.f, false);

        // Top-right: "SECURE SYSTEM" indicator + Settings icon button
        const float ssW = measureTextW(menuFont, "SECURE SYSTEM", 14, false);
        drawTextLeft(window, menuFont, "SECURE SYSTEM", 14, sf::Color::White,
                     settingsBtnX - 38.f - ssW, 38.f, false);
        sf::RectangleShape topSq({10.f, 10.f});
        topSq.setPosition({settingsBtnX - 24.f, 41.f});
        topSq.setFillColor(Ui::green());
        window.draw(topSq);

        // Settings icon button
        const bool setHov = (curHover == 2) || settingsOpen;
        sf::RectangleShape setBtn({settingsBtnW, settingsBtnH});
        setBtn.setPosition({settingsBtnX, settingsBtnY});
        setBtn.setFillColor(setHov ? sf::Color(14, 42, 22, 235) : sf::Color(Ui::panelFill().r, Ui::panelFill().g, Ui::panelFill().b, 220));
        setBtn.setOutlineColor(setHov ? Ui::green() : Ui::textMuted());
        setBtn.setOutlineThickness(setHov ? 2.f : 1.5f);
        window.draw(setBtn);
        drawSettingsSlidersIcon(window, settingsBtnX, settingsBtnY, settingsBtnW, settingsBtnH,
                                setHov ? Ui::green() : Ui::textBody());

        // --- CARD 1: DELIVERABLE 1: THE LIVING VAULT ---
        {
            const bool hov = (curHover == 0);
            const sf::Color borderCol = hov ? Ui::green() : sf::Color(Ui::green().r, Ui::green().g, Ui::green().b, 175);

            sf::RectangleShape card({cardW, cardH});
            card.setPosition({card1X, cardY});
            card.setFillColor(hov ? sf::Color(12, 34, 24, 240) : sf::Color(Ui::panelFill().r, Ui::panelFill().g, Ui::panelFill().b, 232));
            card.setOutlineColor(borderCol);
            card.setOutlineThickness(hov ? 2.5f : 1.5f);
            window.draw(card);
            drawCornerAccents(window, card1X, cardY, cardW, cardH, Ui::green(), 16.f, 3.f);

            // Top badges
            sf::RectangleShape badge1({120.f, 26.f});
            badge1.setPosition({card1X + 28.f, cardY + 26.f});
            badge1.setFillColor(sf::Color(Ui::green().r, Ui::green().g, Ui::green().b, 30));
            badge1.setOutlineColor(Ui::green());
            badge1.setOutlineThickness(1.f);
            window.draw(badge1);
            drawTextCenter(window, menuFont, "UNLOCKED", 12, Ui::green(), card1X + 28.f + 60.f, cardY + 31.f, true);

            drawTextLeft(window, menuFont, "D1 // TREES & HEAPS", 12, Ui::gold(), card1X + cardW - 196.f, cardY + 31.f, false);

            // Divider
            sf::RectangleShape div({cardW - 56.f, 1.f});
            div.setPosition({card1X + 28.f, cardY + 70.f});
            div.setFillColor(sf::Color(Ui::green().r, Ui::green().g, Ui::green().b, 80));
            window.draw(div);

            // Unlocked padlock accent
            drawPadlockIcon(window, card1X + cardW * 0.5f, cardY + 132.f, Ui::green(), true);

            // Title
            drawTextCenter(window, menuFont, "DELIVERABLE 1", 16, Ui::gold(),
                           card1X + cardW * 0.5f, cardY + 178.f, true);
            drawTextCenter(window, menuFont, "The Living Vault", 30, sf::Color::White,
                           card1X + cardW * 0.5f, cardY + 206.f, true);

            // Description
            drawTextCenter(window, bodyFont, "Binary Trees, BST, AVL Trees & Max-Heap Heist", 16,
                           Ui::textBody(), card1X + cardW * 0.5f, cardY + 262.f, false);
            drawTextCenter(window, bodyFont, "Vault_Heist.exe", 14,
                           Ui::textMuted(), card1X + cardW * 0.5f, cardY + 290.f, false);

            // Bottom action bar
            const float btnX = card1X + 36.f;
            const float btnY = cardY + cardH - 76.f;
            const float btnW = cardW - 72.f;
            const float btnH = 48.f;
            sf::RectangleShape btn({btnW, btnH});
            btn.setPosition({btnX, btnY});
            btn.setFillColor(hov ? Ui::green() : sf::Color(10, 62, 24, 220));
            btn.setOutlineColor(Ui::green());
            btn.setOutlineThickness(2.f);
            window.draw(btn);
            drawTextCenter(window, menuFont, "LAUNCH  DELIVERABLE 1", 16,
                           hov ? sf::Color(4, 14, 6) : sf::Color::White,
                           btnX + btnW * 0.5f, btnY + 14.f, true);
        }

        // --- CARD 2: DELIVERABLE 2: THE ESCAPE NETWORK ---
        {
            const bool hov = (curHover == 1);
            const sf::Color accent = d2Unlocked ? Ui::green() : Ui::red();
            const sf::Color borderCol = hov ? accent : sf::Color(accent.r, accent.g, accent.b, 175);

            sf::RectangleShape card({cardW, cardH});
            card.setPosition({card2X, cardY});
            if (d2Unlocked) {
                card.setFillColor(hov ? sf::Color(12, 34, 24, 240) : sf::Color(Ui::panelFill().r, Ui::panelFill().g, Ui::panelFill().b, 232));
            } else {
                card.setFillColor(hov ? sf::Color(36, 16, 22, 240) : sf::Color(Ui::panelFill().r, Ui::panelFill().g, Ui::panelFill().b, 232));
            }
            card.setOutlineColor(borderCol);
            card.setOutlineThickness(hov ? 2.5f : 1.5f);
            window.draw(card);
            drawCornerAccents(window, card2X, cardY, cardW, cardH, accent, 16.f, 3.f);

            // Top badges
            sf::RectangleShape badge2({120.f, 26.f});
            badge2.setPosition({card2X + 28.f, cardY + 26.f});
            badge2.setFillColor(sf::Color(accent.r, accent.g, accent.b, 30));
            badge2.setOutlineColor(accent);
            badge2.setOutlineThickness(1.f);
            window.draw(badge2);
            drawTextCenter(window, menuFont, d2Unlocked ? "UNLOCKED" : "LOCKED", 12,
                           accent, card2X + 28.f + 60.f, cardY + 31.f, true);

            drawTextLeft(window, menuFont, "D2 // GRAPH NETWORK", 12,
                         d2Unlocked ? Ui::cyan() : Ui::amber(),
                         card2X + cardW - 200.f, cardY + 31.f, false);

            // Divider
            sf::RectangleShape div({cardW - 56.f, 1.f});
            div.setPosition({card2X + 28.f, cardY + 70.f});
            div.setFillColor(sf::Color(accent.r, accent.g, accent.b, 80));
            window.draw(div);

            // Padlock icon
            drawPadlockIcon(window, card2X + cardW * 0.5f, cardY + 132.f, accent, d2Unlocked);

            // Title
            drawTextCenter(window, menuFont, "DELIVERABLE 2", 16, Ui::amber(),
                           card2X + cardW * 0.5f, cardY + 178.f, true);
            drawTextCenter(window, menuFont, "The Escape Network", 30, sf::Color::White,
                           card2X + cardW * 0.5f, cardY + 206.f, true);

            // Description
            drawTextCenter(window, bodyFont, "Graph Traversal, Shortest Path & Escape Routing", 16,
                           d2Unlocked ? Ui::textBody() : Ui::textMuted(),
                           card2X + cardW * 0.5f, cardY + 262.f, false);
            drawTextCenter(window, bodyFont, d2Unlocked ? "VaultHeist_EscapeNetwork.exe" : "Password required to unlock", 14,
                           d2Unlocked ? Ui::textMuted() : Ui::amber(),
                           card2X + cardW * 0.5f, cardY + 290.f, false);

            // Bottom action bar
            const float btnX = card2X + 36.f;
            const float btnY = cardY + cardH - 76.f;
            const float btnW = cardW - 72.f;
            const float btnH = 48.f;
            sf::RectangleShape btn({btnW, btnH});
            btn.setPosition({btnX, btnY});
            if (d2Unlocked) {
                btn.setFillColor(hov ? Ui::green() : sf::Color(10, 62, 24, 220));
                btn.setOutlineColor(Ui::green());
            } else {
                btn.setFillColor(hov ? Ui::red() : sf::Color(68, 18, 22, 220));
                btn.setOutlineColor(Ui::red());
            }
            btn.setOutlineThickness(2.f);
            window.draw(btn);
            drawTextCenter(window, menuFont,
                           d2Unlocked ? "LAUNCH  DELIVERABLE 2" : "UNLOCK  WITH  PASSWORD",
                           16,
                           hov ? sf::Color(10, 12, 14) : sf::Color::White,
                           btnX + btnW * 0.5f, btnY + 14.f, true);
        }

        // --- SETTINGS POPOVER (inline on the same screen) ---
        if (settingsOpen && !demoPromptOpen) {
            sf::RectangleShape pop({settingsPopW, settingsPopH});
            pop.setPosition({settingsPopX, settingsPopY});
            pop.setFillColor(sf::Color(Ui::panelFill().r, Ui::panelFill().g, Ui::panelFill().b, 246));
            pop.setOutlineColor(Ui::green());
            pop.setOutlineThickness(2.f);
            window.draw(pop);
            drawCornerAccents(window, settingsPopX, settingsPopY, settingsPopW, settingsPopH, Ui::green(), 10.f, 2.f);

            drawTextLeft(window, menuFont, "MASTER VOLUME", 13, Ui::textBody(),
                         settingsPopX + 22.f, settingsPopY + 18.f, true);

            const std::string volStr = std::to_string(volumePct) + "%";
            const float volW = measureTextW(menuFont, volStr, 14, true);
            drawTextLeft(window, menuFont, volStr, 14, Ui::gold(),
                         settingsPopX + settingsPopW - 22.f - volW, settingsPopY + 17.f, true);

            // Track background
            sf::RectangleShape track({sliderW, sliderH});
            track.setPosition({sliderX, sliderY});
            track.setFillColor(Ui::bgNavy());
            track.setOutlineColor(Ui::textMuted());
            track.setOutlineThickness(1.f);
            window.draw(track);

            // Filled portion
            float ratio = static_cast<float>(volumePct) / 100.f;
            sf::RectangleShape fill({sliderW * ratio, sliderH});
            fill.setPosition({sliderX, sliderY});
            fill.setFillColor(Ui::green());
            window.draw(fill);

            // Thumb
            sf::RectangleShape thumb({14.f, 22.f});
            thumb.setPosition({sliderX + sliderW * ratio - 7.f, sliderY - 6.f});
            thumb.setFillColor(Ui::gold());
            thumb.setOutlineColor(sf::Color::White);
            thumb.setOutlineThickness(1.f);
            window.draw(thumb);
        }

        // --- FOOTER (exact match to Vault_Heist main menu) ---
        sf::RectangleShape bottomLine({static_cast<float>(W) - 32.f, 1.f});
        bottomLine.setPosition({16.f, static_cast<float>(H) - 64.f});
        bottomLine.setFillColor(Ui::green());
        window.draw(bottomLine);

        sf::RectangleShape blSq({10.f, 10.f});
        blSq.setPosition({32.f, static_cast<float>(H) - 44.f});
        blSq.setFillColor(Ui::green());
        window.draw(blSq);

        sf::RectangleShape brSq({10.f, 10.f});
        brSq.setPosition({static_cast<float>(W) - 42.f, static_cast<float>(H) - 44.f});
        brSq.setFillColor(Ui::green());
        window.draw(brSq);

        drawTextLeft(window, menuFont, "VAULT HEIST LAUNCHER  |  v1.0.0", 14,
                     sf::Color::White, 58.f, static_cast<float>(H) - 48.f, false);

        const float stW = measureTextW(bodyFont, statusMsg, 15, false);
        drawTextLeft(window, bodyFont, statusMsg, 15, statusColor,
                     static_cast<float>(W) - 60.f - stW, static_cast<float>(H) - 49.f, false);

        // --- DEMO PASSWORD MODAL (exact match to Vault_Heist run_render.inc) ---
        if (demoPromptOpen) {
            sf::RectangleShape dim({static_cast<float>(W), static_cast<float>(H)});
            dim.setFillColor(sf::Color(4, 10, 6, 195));
            window.draw(dim);

            sf::RectangleShape modalBox({modalW, modalH});
            modalBox.setPosition({modalX, modalY});
            modalBox.setFillColor(sf::Color(5, 14, 8, 244));
            modalBox.setOutlineColor(Ui::green());
            modalBox.setOutlineThickness(2.f);
            window.draw(modalBox);
            drawCornerAccents(window, modalX, modalY, modalW, modalH, Ui::green(), 14.f, 3.f);

            drawTextCenter(window, menuFont, "UNLOCK DELIVERABLE 2 (DEMO)", 18,
                           Ui::green(), modalX + modalW * 0.5f, modalY + 20.f, true);
            drawTextCenter(window, menuFont, "Enter demo password.", 14,
                           sf::Color::White, modalX + modalW * 0.5f, modalY + 52.f, false);

            // Input field
            const float ix = modalX + 36.f;
            const float iy = modalY + 86.f;
            const float iw = modalW - 72.f;
            const float ih = 42.f;
            sf::RectangleShape inputBox({iw, ih});
            inputBox.setPosition({ix, iy});
            inputBox.setFillColor(Ui::bgNavy());
            inputBox.setOutlineColor(Ui::green());
            inputBox.setOutlineThickness(1.5f);
            window.draw(inputBox);

            char maskBuf[34];
            for (int k = 0; k < demoPasswordLen; ++k) maskBuf[k] = '*';
            bool showCursor = (static_cast<int>(animClock.getElapsedTime().asSeconds() * 2.5f) % 2 == 0);
            if (demoPasswordLen < 32 && showCursor) {
                maskBuf[demoPasswordLen] = '_';
                maskBuf[demoPasswordLen + 1] = '\0';
            } else {
                maskBuf[demoPasswordLen] = '\0';
            }
            drawTextLeft(window, menuFont, maskBuf, 18, Ui::green(), ix + 14.f, iy + 9.f, false);

            // Submit button
            const bool subHov = insideRect(mx, my, modalX + 36.f, modalY + 148.f, 180.f, 38.f);
            sf::RectangleShape subBox({180.f, 38.f});
            subBox.setPosition({modalX + 36.f, modalY + 148.f});
            subBox.setFillColor(subHov ? Ui::green() : sf::Color(10, 72, 26));
            subBox.setOutlineColor(Ui::green());
            subBox.setOutlineThickness(2.f);
            window.draw(subBox);
            drawTextCenter(window, menuFont, "Submit [Enter]", 14,
                           subHov ? sf::Color(4, 14, 6) : sf::Color::White,
                           modalX + 36.f + 90.f, modalY + 158.f, true);

            // Cancel button
            const bool canHov = insideRect(mx, my, modalX + modalW - 216.f, modalY + 148.f, 180.f, 38.f);
            sf::RectangleShape canBox({180.f, 38.f});
            canBox.setPosition({modalX + modalW - 216.f, modalY + 148.f});
            canBox.setFillColor(canHov ? sf::Color(14, 38, 20) : sf::Color(5, 16, 8));
            canBox.setOutlineColor(canHov ? Ui::green() : Ui::textMuted());
            canBox.setOutlineThickness(1.5f);
            window.draw(canBox);
            drawTextCenter(window, menuFont, "Cancel [Esc]", 14,
                           canHov ? sf::Color::White : Ui::textMuted(),
                           modalX + modalW - 216.f + 90.f, modalY + 158.f, false);
        }

        window.display();
    }

    VaultLauncher::closeChildHandle(activeChild);
    return 0;
}
