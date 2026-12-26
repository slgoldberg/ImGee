// ============================================================================
// ImGee Headless Smoke & Stack-Integrity Test Runner (tests/main_smoke.cpp)
// ============================================================================

#define IMGEE_ENABLE_GLOBAL_NAMESPACES
#include "imgee.h"
#include "imgee_demo.h"
#include "imgui_internal.h"
#include "imgee_test_common.h"

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>
#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#if defined(IMGEE_HAS_IMGWINDOW)
#error "IMGEE_HAS_IMGWINDOW must not be defined in pure standalone builds"
#endif

#if !defined(IMGUI_TIMED_TOOLTIP_TYPOGRAPHY_BRIDGE_DEFINED)
#error "Forward include order (TimedTooltip BEFORE Typography in imgee.h) failed to activate TimedTooltip <-> Typography bridge"
#endif

#if IMGEE_FILEPATHS_FORCE_RELATIVE != 0
#error "IMGEE_FILEPATHS_FORCE_RELATIVE must default to 0 in pure standalone builds"
#endif

namespace {

// Valid 67-byte 1x1 RGBA red PNG
static const unsigned char kTinyRedPng[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
    0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4,
    0x89, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x44, 0x41,
    0x54, 0x78, 0x9C, 0x63, 0xF8, 0xCF, 0xC0, 0xF0,
    0x1F, 0x00, 0x05, 0x00, 0x01, 0xFF, 0x89, 0x99,
    0x3D, 0x1D, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45,
    0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82
};

// Valid 69-byte 2x1 RGBA green PNG (used to distinguish subpath vs flattened image resolution)
static const unsigned char kTiny2x1GreenPng[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
    0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x06, 0x00, 0x00, 0x00, 0xF4, 0x22, 0x7F,
    0x8A, 0x00, 0x00, 0x00, 0x0C, 0x49, 0x44, 0x41,
    0x54, 0x78, 0x9C, 0x63, 0x60, 0xF8, 0x0F, 0x81,
    0x00, 0x0F, 0xF9, 0x03, 0xFD, 0xD8, 0x39, 0x71,
    0x41, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E,
    0x44, 0xAE, 0x42, 0x60, 0x82
};

struct MockGpuState {
    uintptr_t nextHandle = 100;
    int createdCount = 0;
    int deletedCount = 0;
    int namedLookups = 0;
    int shutdownCalls = 0;
};

struct StackSnapshot {
    int colorSize;
    int styleVarSize;
    int fontSize;
    int groupSize;

    static StackSnapshot Capture() {
        ImGuiContext& g = *GImGui;
        StackSnapshot s;
        s.colorSize    = g.ColorStack.Size;
        s.styleVarSize = g.StyleVarStack.Size;
        s.fontSize     = g.FontStack.Size;
        s.groupSize    = g.GroupStack.Size;
        return s;
    }

    void VerifyBalanced(const char* sectionName) const {
        ImGuiContext& g = *GImGui;
        if (g.ColorStack.Size != colorSize ||
            g.StyleVarStack.Size != styleVarSize ||
            g.FontStack.Size != fontSize ||
            g.GroupStack.Size != groupSize) {
            std::fprintf(stderr,
                "[FAIL] Stack imbalance in section '%s': Color(%d->%d) StyleVar(%d->%d) Font(%d->%d) Group(%d->%d)\n",
                sectionName,
                colorSize, g.ColorStack.Size,
                styleVarSize, g.StyleVarStack.Size,
                fontSize, g.FontStack.Size,
                groupSize, g.GroupStack.Size);
            std::exit(1);
        }
    }
};

struct AtlasFonts {
    ImFont* regular16  = nullptr;
    ImFont* bold16     = nullptr;
    ImFont* small9     = nullptr;
    ImFont* baseline14 = nullptr;
    ImFont* compact12  = nullptr;
    ImFont* wideBold24 = nullptr;
};

static AtlasFonts PrepareHeadlessFontAtlas(ImGuiIO& io) {
    AtlasFonts fonts;
    ImFontConfig regCfg;
    regCfg.SizePixels = 16.0f;
    fonts.regular16 = io.Fonts->AddFontDefault(&regCfg);

    ImFontConfig boldCfg;
    boldCfg.SizePixels = 16.0f;
    fonts.bold16 = io.Fonts->AddFontDefault(&boldCfg);

    ImFontConfig smallCfg;
    smallCfg.SizePixels = 9.0f;
    fonts.small9 = io.Fonts->AddFontDefault(&smallCfg);

    ImFontConfig base14Cfg;
    base14Cfg.SizePixels = 14.0f;
    fonts.baseline14 = io.Fonts->AddFontDefault(&base14Cfg);

    ImFontConfig comp12Cfg;
    comp12Cfg.SizePixels = 12.0f;
    fonts.compact12 = io.Fonts->AddFontDefault(&comp12Cfg);

    ImFontConfig wide24Cfg;
    wide24Cfg.SizePixels = 24.0f;
    fonts.wideBold24 = io.Fonts->AddFontDefault(&wide24Cfg);

    // Intentionally leave io.FontDefault == nullptr to verify X-Plane / ImgWindow fallback behavior
    io.FontDefault = nullptr;

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
#else
    unsigned char* pixels = nullptr;
    int width = 0;
    int height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    IMGEE_TEST_CHECK(pixels != nullptr && width > 0 && height > 0);
    io.Fonts->SetTexID((ImTextureID)(uintptr_t)1);
#endif
    return fonts;
}

static void CompleteHeadlessRenderTextures() {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
    ImDrawData* drawData = ImGui::GetDrawData();
    if (drawData && drawData->Textures) {
        for (ImTextureData* tex : *drawData->Textures) {
            if (tex && tex->Status != ImTextureStatus_OK && tex->Status != ImTextureStatus_Destroyed) {
                if (tex->Status == ImTextureStatus_WantDestroy) {
                    tex->SetTexID(ImTextureID_Invalid);
                    tex->SetStatus(ImTextureStatus_Destroyed);
                } else {
                    tex->SetTexID((ImTextureID)(uintptr_t)(10 + tex->UniqueID));
                    tex->SetStatus(ImTextureStatus_OK);
                }
            }
        }
    }
#endif
}

} // namespace

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;

    IMGEE_TEST_CHECK(ImGeeTests::VerifyHostileMacrosCompilation() == 42);
    IMGEE_TEST_CHECK(ImGeeTests::VerifyStandaloneOptOuts() == 7);

    // Verify isolated ImGeeStbi decodes our 1x1 PNG cleanly in memory
    {
        int w = 0, h = 0;
        unsigned char* decoded = ImGeeStbi::LoadFromMemory(kTinyRedPng, sizeof(kTinyRedPng), &w, &h);
        IMGEE_TEST_CHECK(decoded != nullptr && w == 1 && h == 1);
        IMGEE_TEST_CHECK(decoded[0] == 255 && decoded[1] == 0 && decoded[2] == 0 && decoded[3] == 255);
        ImGeeStbi::ImageFree(decoded);
    }

    // Write temporary PNG file to test MarkdownConfig::baseDir + HostBackend texture upload/teardown
    const std::string tempPngName = "imgee_ci_test_pixel.png";
    {
        std::ofstream ofs(tempPngName.c_str(), std::ios::binary | std::ios::trunc);
        IMGEE_TEST_CHECK(ofs.good());
        ofs.write(reinterpret_cast<const char*>(kTinyRedPng), static_cast<std::streamsize>(sizeof(kTinyRedPng)));
    }

    MockGpuState gpuState;
    ImGee::HostBackend backend;
    backend.UserData = &gpuState;
    backend.CreateTextureRGBA8 = [](const unsigned char* pixels, int width, int height, void* ud) -> ImTextureID {
        auto* st = static_cast<MockGpuState*>(ud);
        if (!pixels || width <= 0 || height <= 0) return (ImTextureID)0;
        st->createdCount++;
        return (ImTextureID)(st->nextHandle++);
    };
    backend.DeleteTexture = [](ImTextureID texId, void* ud) {
        auto* st = static_cast<MockGpuState*>(ud);
        if (texId != (ImTextureID)0) {
            st->deletedCount++;
        }
    };
    backend.ResolveNamedTexture = [](const char* name, ImVec2* outSize, void* ud) -> ImTextureID {
        auto* st = static_cast<MockGpuState*>(ud);
        if (name && std::string(name) == "test_logo") {
            st->namedLookups++;
            if (outSize) *outSize = ImVec2(16.0f, 16.0f);
            return (ImTextureID)(uintptr_t)77;
        }
        return (ImTextureID)0;
    };
    backend.GetScaleFactor = [](void*) -> float { return 1.0f; };
    ImGee::SetHostBackend(backend);
    ImGee::AddShutdownHandler([]() {});

    IMGUI_CHECKVERSION();
    ImGuiContext* ctx = ImGui::CreateContext();
    IMGEE_TEST_CHECK(ctx != nullptr);

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1280.0f, 800.0f);
    io.DeltaTime = 1.0f / 60.0f;
    AtlasFonts atlasFonts = PrepareHeadlessFontAtlas(io);
    IMGEE_TEST_CHECK(atlasFonts.regular16 != nullptr && atlasFonts.small9 != nullptr);
    IMGEE_TEST_CHECK(io.FontDefault == nullptr);
    IMGEE_TEST_CHECK(ImGui::TimedTooltip::Detail::GetBaseFontResolver() != nullptr);

    // Verify all curated theme presets maintain balanced stacks and valid style colors
    ImGui::StyleColorsCharcoal();
    ImGui::StyleColorsRusty();
    ImGui::ApplyDefaultTheme();

    float sliderVal = 0.5f;
    int   intVal    = 42;
    int   comboIdx  = 1;
    bool  flagVal   = true;
    static const char* const kComboItems[] = { "Cockpit", "Chase", "Circle", "Tower" };
    static const char* const kComboTips[]  = { "**Cockpit**", "**Chase**", "**Circle**", "**Tower**" };

    ImGui::MarkdownConfig mdCfg;
    mdCfg.baseDir = ".";

    const std::string sampleMarkdown =
        "# Avionics Status Briefing\n"
        "## Flight Controls & Telemetry\n"
        "Configure **autopilot**, *yaw damper*, ~~legacy~~, ++active++, and `NAV1` modes.\n\n"
        "- Primary bus: <badge=success>ONLINE</badge> <pill=info>v1.0.0</pill>\n"
        "- Shortcut: Press <kbd>Ctrl+G</kbd> or click :gear: / `↺`.\n\n"
        "<center>Centered Flight-Deck Advisory</center>\n\n"
        "| Subsystem | Channel | Status |\n"
        "| :--- | :---: | ---: |\n"
        "| FMS-1 | Dual | Nominal |\n"
        "|XPDR | Mode-S | 1200 |\n\n"
        "```cpp\n"
        "ImGui::SliderWithReset(\"Gain\", &gain, 1.0f, 0.0f, 2.0f);\n"
        "```\n\n"
        "![Named](test_logo) ![Local](imgee_ci_test_pixel.png =16x16)\n";

    for (int frame = 0; frame < 3; ++frame) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
        io.AddMousePosEvent(120.0f, 120.0f);
#else
        io.MousePos = ImVec2(120.0f, 120.0f);
#endif
        ImGui::NewFrame();

        StackSnapshot rootSnap = StackSnapshot::Capture();

        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f));
        ImGui::SetNextWindowSize(ImVec2(900.0f, 700.0f));
        ImGui::Begin("ImGee Headless Smoke Window", nullptr, ImGuiWindowFlags_NoSavedSettings);

        {
            StackSnapshot s = StackSnapshot::Capture();
            MD::Text(sampleMarkdown, &mdCfg);
            (void)ImGui::ButtonMD("**Arm** :plane:", ImVec2(120.0f, 0.0f));
            s.VerifyBalanced("MarkdownExt & ButtonMD");
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
            IMGEE_TEST_CHECK(!GImGui->CurrentWindow->DC.IsSameLine);
#endif
        }

        {
            // Regression suite: quote delimiters after opening emphasis, outer emphasis across links, and nested code spans
            struct FormatRecord {
                ImGui::MarkdownFormatType type;
                int level;
                char emphasisChar;
                bool start;
            };
            std::vector<FormatRecord> formatLog;

            ImGui::MarkdownConfig regCfg = mdCfg;
            regCfg.userData = &formatLog;
            regCfg.formatCallback = [](const ImGui::MarkdownFormatInfo& info, bool start) {
                if (info.config && info.config->userData) {
                    auto* log = static_cast<std::vector<FormatRecord>*>(info.config->userData);
                    log->push_back({ info.type, info.level, info.emphasisChar, start });
                }
                ImGui::defaultMarkdownFormatCallback(info, start);
            };

            // 1. Quotes after opening emphasis delimiter: (*"Italic In Quotes"*) and *"Quoted Italic"*
            formatLog.clear();
            const std::string qDoc = "(*\"Italic In Quotes\"*) and *\"Quoted Italic\"*";
            ImGui::Markdown::Render(qDoc.c_str(), qDoc.length(), regCfg);
            int qItalicCount = 0;
            for (const auto& ev : formatLog) {
                if (ev.type == ImGui::MarkdownFormatType::EMPHASIS && ev.emphasisChar == '*' && ev.level == 1 && ev.start) {
                    ++qItalicCount;
                }
            }
            IMGEE_TEST_CHECK(qItalicCount == 2);

            // 2. Enclosing links preserving outer emphasis: **[Linked Heading](#slug)** and *[Italic Link](url)*
            formatLog.clear();
            const std::string lDoc = "**[Linked Heading](#slug)** and *[Italic Link](url)*";
            ImGui::Markdown::Render(lDoc.c_str(), lDoc.length(), regCfg);
            bool sawBoldLink = false;
            bool sawItalicLink = false;
            for (const auto& ev : formatLog) {
                if (ev.type == ImGui::MarkdownFormatType::EMPHASIS && ev.emphasisChar == '*' && ev.start) {
                    if (ev.level == 2) sawBoldLink = true;
                    if (ev.level == 1) sawItalicLink = true;
                }
            }
            IMGEE_TEST_CHECK(sawBoldLink);
            IMGEE_TEST_CHECK(sawItalicLink);

            // 3. Nested inline code span inside bold emphasis: **Bold text with (`code span`) inside**
            formatLog.clear();
            const std::string cDoc = "**Bold text with (`code span`) inside**";
            ImGui::Markdown::Render(cDoc.c_str(), cDoc.length(), regCfg);
            bool sawOuterBoldStart = false;
            bool sawOuterBoldEnd = false;
            bool sawNestedCodeStart = false;
            bool sawNestedCodeEnd = false;
            for (const auto& ev : formatLog) {
                if (ev.type == ImGui::MarkdownFormatType::EMPHASIS) {
                    if (ev.emphasisChar == '*' && ev.level == 2) {
                        if (ev.start) sawOuterBoldStart = true;
                        else sawOuterBoldEnd = true;
                    } else if (ev.emphasisChar == '`' && ev.level == 1) {
                        if (ev.start) sawNestedCodeStart = true;
                        else sawNestedCodeEnd = true;
                    }
                }
            }
            IMGEE_TEST_CHECK(sawOuterBoldStart);
            IMGEE_TEST_CHECK(sawOuterBoldEnd);
            IMGEE_TEST_CHECK(sawNestedCodeStart);
            IMGEE_TEST_CHECK(sawNestedCodeEnd);
        }

        {
            StackSnapshot s = StackSnapshot::Capture();
            ImGui::StyledText("Bus <b>A</b> <i>status</i>: <badge=primary>OK</badge> <icon gear /> <img name=\"test_logo\" width=12 height=12 />");
            ImGui::StyledTextWrapped("Wrapped <b>styled</b> telemetry <color=#44cc88>nominal</color>.");
            s.VerifyBalanced("Typography & StyledText");
        }

        {
            StackSnapshot s = StackSnapshot::Capture();
            ImGui::Icon("gear");
            ImGui::SameLine();
            (void)ImGui::IconButton("##cfg_btn", "gear", ImVec2(0, 0), "Configure");
            ImGui::SameLine();
            (void)ImGui::ButtonIcon("Reset", "undo", ImVec2(0, 0), false, "Restore baseline");
            ImGui::Badge("ACTIVE", ImGui::ImGuiBadgeVariant_Success);
            ImGui::SameLine();
            ImGui::Pill("GPS", ImGui::ImGuiBadgeVariant_Info);
            ImGui::SameLine();
            ImGui::Kbd("Alt+R");
            ImGui::Spinner("##spin");
            ImGui::RadialTimer("Hold", 0.65f);
            ImGui::CountdownTimer("Window", 3.5f, 10.0f);
            (void)ImGui::CopyButton("##copy_test", "N450GA");
            (void)ImGui::ButtonLink("Briefing");
            TimedTooltip::Text("Plain stationary tooltip.");
            ImGui::TextLink("Quick Reference");
            TimedTooltip::TextMD("Rich **Markdown** stationary tooltip.");
            s.VerifyBalanced("Core Widgets & TimedTooltip");
        }

        {
            StackSnapshot s = StackSnapshot::Capture();
            (void)ImGui::MouseWheelSlider("Gain", &sliderVal, 0.0f, 1.0f);
            (void)ImGui::PercentSlider("Dimmer", &sliderVal, 0.0f, 1.0f);
            (void)ImGui::SliderWithReset("Pitch", &sliderVal, 0.5f, 0.0f, 1.0f);
            (void)ImGui::SliderWithReset("Channel", &intVal, 42, 0, 100);
            (void)ImGui::DragWithReset("Trim", &sliderVal, 0.5f, 0.01f, -1.0f, 1.0f);
            (void)ImGui::MouseWheelCombo("Mode", &comboIdx, kComboItems, 4, -1, false, kComboTips);
            (void)ImGui::ComboWithReset("Preset", &comboIdx, 1, kComboItems, 4, -1, true, nullptr, kComboTips);
            (void)ImGui::MouseWheelCheckbox("Autothrottle", &flagVal);
            s.VerifyBalanced("MouseWheelControls & Reset-with-Undo");
        }

        {
            StackSnapshot s = StackSnapshot::Capture();
            ImGeeTests::RunReverseOrderKnobsFrame();
            s.VerifyBalanced("ReverseOrder Knobs");
        }

        {
            StackSnapshot s = StackSnapshot::Capture();
            ImGeeTests::RunReverseOrderTogglesAndPopupsFrame();
            s.VerifyBalanced("ReverseOrder Toggles & Popups");
        }

        ImGui::End();
        rootSnap.VerifyBalanced("Frame Root");

        ImGui::Render();
        CompleteHeadlessRenderTextures();
    }

    // -------------------------------------------------------------------------
    // Wave 1A Test 1: TimedTooltip Base-Font Isolation & perfect_size Parity
    // -------------------------------------------------------------------------
    {
        TimedTooltip::TooltipConfig instantCfg = TimedTooltip::GetConfig();
        instantCfg.hover_delay_cycles = 6;

        ImGuiID idTxtBase   = 0x77000101u;
        ImGuiID idTxtSmall  = 0x77000102u;
        ImGuiID idMdBase    = 0x77000103u;
        ImGuiID idMdSmall   = 0x77000104u;
        ImGuiID idProxyOpen = 0x77000105u;

        bool proxyOpenedAtLeastOnce = false;
        auto runSingleTooltipFrame = [&](int mode, bool expectOpen) {
            ImGui::NewFrame();
            StackSnapshot rootSnap = StackSnapshot::Capture();
            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f));
            ImGui::SetNextWindowSize(ImVec2(600.0f, 400.0f));
            ImGui::Begin("FontIsolationTestWindow", nullptr, ImGuiWindowFlags_NoSavedSettings);

            IMGEE_TEST_CHECK(ImGui::GetFont() == atlasFonts.regular16);
            if (mode == 0) {
                (void)TimedTooltip::TextProxy(idTxtBase, true, &instantCfg, "%s",
                    "Stationary base-font isolation check across multiple words for wrapping parity.");
            } else if (mode == 1) {
                (void)TimedTooltip::TextMDProxy(idMdBase, true, &instantCfg, "%s",
                    "Stationary **Markdown** *inline* `code` isolation check across words.");
            } else {
                // Enter a compact caller PushFont(small9) scope (simulating a footer toolbar)
                StackSnapshot smallSnap = StackSnapshot::Capture();
                ImGui::ImGeeCompat::PushFont(atlasFonts.small9);
                IMGEE_TEST_CHECK(ImGui::GetFont() == atlasFonts.small9);
                IMGEE_TEST_CHECK(ImGui::GetFontSize() < 12.0f);

                if (mode == 2) {
                    (void)TimedTooltip::TextProxy(idTxtSmall, true, &instantCfg, "%s",
                        "Stationary base-font isolation check across multiple words for wrapping parity.");
                } else if (mode == 3) {
                    (void)TimedTooltip::TextMDProxy(idMdSmall, true, &instantCfg, "%s",
                        "Stationary **Markdown** *inline* `code` isolation check across words.");
                } else if (mode == 4) {
                    bool opened = TimedTooltip::BeginStationaryTooltipProxy(idProxyOpen, true, &instantCfg);
                    if (expectOpen) {
                        IMGEE_TEST_CHECK(opened);
                    }
                    if (opened) {
                        proxyOpenedAtLeastOnce = true;
                        // Inside the tooltip window, the active font MUST be isolated to regular16, NOT small9!
                        IMGEE_TEST_CHECK(ImGui::GetFont() == atlasFonts.regular16);
                        IMGEE_TEST_CHECK(ImGui::GetFontSize() >= 15.0f);
                        ImGui::TextUnformatted("Isolated body copy");
                        TimedTooltip::EndStationaryTooltip(idProxyOpen);
                    }
                }

                // Caller's small9 font must still be active on the caller window before PopFont!
                IMGEE_TEST_CHECK(ImGui::GetFont() == atlasFonts.small9);
                ImGui::PopFont();
                smallSnap.VerifyBalanced("TimedTooltip Base-Font Isolation");
            }

            if (expectOpen) {
                TimedTooltip::ClearActiveTooltip();
            }
            ImGui::End();
            rootSnap.VerifyBalanced("FontIsolationTestWindow Root");
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        };

        for (int mode = 0; mode < 5; ++mode) {
            for (int df = 0; df < instantCfg.hover_delay_cycles; ++df) {
                runSingleTooltipFrame(mode, df == instantCfg.hover_delay_cycles - 1);
            }
        }
        IMGEE_TEST_CHECK(proxyOpenedAtLeastOnce);

        const auto& stateMap = TimedTooltip::GetTooltipStateMap();
        const auto& stTxtBase  = stateMap.at(idTxtBase);
        const auto& stTxtSmall = stateMap.at(idTxtSmall);
        const auto& stMdBase   = stateMap.at(idMdBase);
        const auto& stMdSmall  = stateMap.at(idMdSmall);

        IMGEE_TEST_CHECK(stTxtBase.perfect_size.x > 0.0f && stTxtBase.perfect_size.y > 0.0f);
        IMGEE_TEST_CHECK(stTxtBase.perfect_size.x == stTxtSmall.perfect_size.x);
        IMGEE_TEST_CHECK(stTxtBase.perfect_size.y == stTxtSmall.perfect_size.y);

        IMGEE_TEST_CHECK(stMdBase.perfect_size.x > 0.0f && stMdBase.perfect_size.y > 0.0f);
        IMGEE_TEST_CHECK(stMdBase.perfect_size.x == stMdSmall.perfect_size.x);
        IMGEE_TEST_CHECK(stMdBase.perfect_size.y == stMdSmall.perfect_size.y);
    }

    // -------------------------------------------------------------------------
    // Wave 1A Test 2: Interactive Markdown Table Tooltips (% Safety, Tristate
    // Sort Cycle, Resize Grips, and <!-- table-preset: ... --> Overrides)
    // -------------------------------------------------------------------------
    {
        struct CapturedTableTips {
            std::vector<std::string> texts;
        } captured;

        const std::string pctTableMd =
            "| Fuel % | Thrust % |\n"
            "| :--- | ---: |\n"
            "| 45% | 92% |\n"
            "| 80% | 65% |\n";

        const std::string suppressedTableMd =
            "| Bus | Volts |\n"
            "| :--- | ---: |\n"
            "| ESS | 28.0V |\n"
            "<!-- table-preset: tooltips=off -->\n";

        const std::string customTipsTableMd =
            "| ICAO | Alt | Mode |\n"
            "| :--- | ---: | :---: |\n"
            "| KSEA | 433 | ILS |\n"
            "<!-- table-preset: col-tooltips=\"Custom **ICAO %s** tip||off\" tip1=\"Custom **Alt** tip\" -->\n";

        auto containsTip = [&](const std::string& needle) -> bool {
            for (const std::string& s : captured.texts) {
                if (s == needle) return true;
            }
            return false;
        };

        ImGui::MarkdownConfig tblCfg;
        tblCfg.userData = &captured;
        tblCfg.tableTooltipCallback = [](ImGuiID, bool, const char* mdText, void* ud) {
            auto* out = static_cast<CapturedTableTips*>(ud);
            if (mdText) out->texts.emplace_back(mdText);
        };

        // Pass A: Verify unsorted tristate header copy, divider grip copy, right-edge grip copy,
        // per-table tooltips=off suppression, and per-column custom/suppressed overrides.
        ImVec2 header0Center(0.0f, 0.0f);
        for (int pass = 0; pass < 2; ++pass) {
            captured.texts.clear();
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
            io.AddMousePosEvent(50.0f, 45.0f);
            io.AddMouseButtonEvent(0, false);
#else
            io.MousePos = ImVec2(50.0f, 45.0f);
            io.MouseDown[0] = false;
#endif
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f));
            ImGui::SetNextWindowSize(ImVec2(600.0f, 500.0f));
            ImGui::Begin("TableTooltipsTestWindow", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar);
            ImVec2 tableTopLeft = ImGui::GetCursorScreenPos();
            header0Center = ImVec2(tableTopLeft.x + 30.0f, tableTopLeft.y + 12.0f);
            MD::Text(pctTableMd, &tblCfg);

            size_t countAfterPct = captured.texts.size();
            MD::Text(suppressedTableMd, &tblCfg);
            // tooltips=off must emit zero tooltip callbacks!
            IMGEE_TEST_CHECK(captured.texts.size() == countAfterPct);

            size_t countBeforeCustom = captured.texts.size();
            MD::Text(customTipsTableMd, &tblCfg);
            IMGEE_TEST_CHECK(captured.texts.size() > countBeforeCustom);

            // Also render pctTableMd through default TimedTooltip::TextMDProxy (tableTooltipCallback = nullptr)
            // while hovered to prove literal '%' characters never misformat or crash vsnprintf!
            ImGui::MarkdownConfig bridgeCfg;
            MD::Text("| N1 %s %d %% | EGT % |\n| :--- | ---: |\n| 98% | 720C |\n", &bridgeCfg);

            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        }

        IMGEE_TEST_CHECK(containsTip("Sort table by **Fuel %** (A to Z)"));
        IMGEE_TEST_CHECK(containsTip("Sort table by **Thrust %** (A to Z)"));
        IMGEE_TEST_CHECK(containsTip("Drag to resize **Fuel %** column\nDouble-click to auto-fit"));
        IMGEE_TEST_CHECK(containsTip("Drag to resize table width\nDouble-click after resizing to toggle **auto-fit layout**"));
        IMGEE_TEST_CHECK(containsTip("Custom **ICAO %s** tip"));
        IMGEE_TEST_CHECK(containsTip("Custom **Alt** tip"));
        IMGEE_TEST_CHECK(!containsTip("Sort table by **Mode** (A to Z)")); // Suppressed via "off" in col-tooltips!

        // Pass B: Click header 0 three times to verify full tristate sort cycle:
        // Click 1 -> Ascending -> next tip is Descending ("Z to A")
        // Click 2 -> Descending -> next tip is Clear sort ("restore default order")
        // Click 3 -> Unsorted -> next tip is Ascending ("A to Z")
        const char* expectedCycle[3] = {
            "Sort **Fuel %** in descending order (Z to A)",
            "Clear sort on **Fuel %** (restore default order)",
            "Sort table by **Fuel %** (A to Z)"
        };

        for (int step = 0; step < 3; ++step) {
            // Frame 1: Mouse down on header 0
            // Frame 2: Mouse release on header 0 (triggers ButtonBehavior pressed!)
            // Frame 3: Hover frame to inspect updated dynamic tooltip string
            for (int sub = 0; sub < 3; ++sub) {
                captured.texts.clear();
                const bool down = (sub == 0);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                io.AddMousePosEvent(header0Center.x, header0Center.y);
                io.AddMouseButtonEvent(0, down);
#else
                io.MousePos = header0Center;
                io.MouseDown[0] = down;
#endif
                ImGui::NewFrame();
                ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f));
                ImGui::SetNextWindowSize(ImVec2(600.0f, 500.0f));
                ImGui::Begin("TableTooltipsTestWindow", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar);
                MD::Text(pctTableMd, &tblCfg);
                ImGui::End();
                ImGui::Render();
                CompleteHeadlessRenderTextures();
            }
            IMGEE_TEST_CHECK(containsTip(expectedCycle[step]));
        }
    }

    // -------------------------------------------------------------------------
    // Wave 1B Test 3: Native Blockquotes & GFM Callout Cards (Fence-Awareness,
    // Host Override Precedence, CalcMarkdownSize, and Nesting Torture Test)
    // -------------------------------------------------------------------------
    {
        // 1. Direct preprocessor fence & indented-code safety check
        const std::string rawFenceDoc =
            "> [!NOTE]\n"
            "> Multi-line note body\n\n"
            "> [!INFO] Same-line info alias\n\n"
            "```cpp\n"
            "> [!WARNING] Inside fenced block must remain literal!\n"
            "> Plain quote inside fence\n"
            "```\n\n"
            "    > [!TIP] Four-space indented code line must remain literal!\n\n"
            "> Standard quote line 1\n"
            ">\n"
            ">tight continuation line 2\n";

        std::string preOut;
        bool preChanged = ImGui::PreprocessMarkdownBlockquotesAndAlerts(rawFenceDoc.c_str(), rawFenceDoc.size(), preOut);
        IMGEE_TEST_CHECK(preChanged);
        IMGEE_TEST_CHECK(preOut.find("<callout type=note>") != std::string::npos);
        IMGEE_TEST_CHECK(preOut.find("Same-line info alias") != std::string::npos);
        IMGEE_TEST_CHECK(preOut.find("<blockquote>\nStandard quote line 1\n\ntight continuation line 2\n</blockquote>") != std::string::npos);
        IMGEE_TEST_CHECK(preOut.find("```cpp\n> [!WARNING] Inside fenced block must remain literal!\n> Plain quote inside fence\n```") != std::string::npos);
        IMGEE_TEST_CHECK(preOut.find("    > [!TIP] Four-space indented code line must remain literal!") != std::string::npos);

        // 2. Host RegisterMarkdownTag("callout", ...) override precedence check
        auto savedCalloutHandler = ImGui::GetCustomMarkdownTags()["callout"];
        int customCalloutHits = 0;
        ImGui::RegisterMarkdownTag("callout", [&customCalloutHits](const std::string& inner, const std::string&) {
            customCalloutHits++;
            ImGui::TextUnformatted(inner.c_str());
        });

        ImGui::NewFrame();
        ImGui::Begin("CalloutOverrideTestWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        MD::Text(rawFenceDoc);
        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();

        // Exactly the 2 real alerts ([!NOTE] and [!INFO]) must invoke the custom handler;
        // the fenced [!WARNING] and 4-space indented [!TIP] must NOT!
        IMGEE_TEST_CHECK(customCalloutHits == 2);

        // Restore built-in default callout renderer
        ImGui::RegisterMarkdownTag("callout", savedCalloutHandler);

        // 3. Nesting Torture Test: Callouts & blockquotes containing fenced code (including literal
        //    "</callout>" inside the fence!), interactive GFM tables, and 3-level nested '> > >' quotes!
        const std::string tortureMd =
            "> [!NOTE] Quick preflight advisory.\n\n"
            "> [!TIP]\n"
            "> Multi-line operational tip with **bold** and `code`.\n\n"
            "> [!WARNING] Crosswind exceeds 25 kt.\n\n"
            "> [!CAUTION]\n"
            "> Do not arm autothrottle on contaminated runway.\n\n"
            "<callout type=\"warning\" title=\"Engine Anti-Ice Required\">\n"
            "Explicit XML callout with custom title.\n"
            "</callout>\n\n"
            "<blockquote>\n"
            "Outer explicit blockquote.\n"
            "<blockquote>Inner nested explicit blockquote.</blockquote>\n"
            "Trailing outer blockquote text.\n"
            "</blockquote>\n\n"
            "> [!IMPORTANT] Integrated Avionics Torture Card\n"
            "> Verify nested fenced code, interactive GFM table, and deep quotes inside one callout:\n"
            ">\n"
            "> ```cpp\n"
            "> // Literal closing tag </callout> inside code fence must NOT break outer card!\n"
            "> if (bus_volts > 24.0f) { arm_avionics(); }\n"
            "> ```\n"
            ">\n"
            "> | Bus | Voltage | Load % |\n"
            "> | :--- | ---: | ---: |\n"
            "> | MAIN-1 | 28.1V | 62% |\n"
            "> | ESS-A | 27.9V | 41% |\n"
            ">\n"
            "> > Second-level quote inside callout\n"
            "> > > Third-level nested quote\n"
            "> > [!TIP] Nested GFM callout inside quote inside callout!\n";

        // Verify CalcMarkdownSize & TimedTooltip::TextMD shrink-wrapping on callouts
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f));
        ImGui::SetNextWindowSize(ImVec2(760.0f, 700.0f));
        ImGui::Begin("TortureCalloutWin", nullptr, ImGuiWindowFlags_NoSavedSettings);

        StackSnapshot snap = StackSnapshot::Capture();
        ImVec2 measuredTorture = MD::CalcMarkdownSize(tortureMd, 520.0f);
        IMGEE_TEST_CHECK(measuredTorture.x > 100.0f && measuredTorture.x <= 540.0f);
        IMGEE_TEST_CHECK(measuredTorture.y > 150.0f);

        MD::TextWrapped(tortureMd);

        TimedTooltip::TooltipConfig ttCfg = TimedTooltip::GetConfig();
        ttCfg.hover_delay_cycles = 6;
        ImGuiID ttCalloutId = 0x77009901u;
        TimedTooltip::GetTooltipStateMap()[ttCalloutId].manual_trigger = true;
        (void)TimedTooltip::TextMDProxy(ttCalloutId, true, &ttCfg, "%s", "> [!TIP] Short callout");
        TimedTooltip::ClearActiveTooltip();

        // Verify short callout in TimedTooltip shrink-wrapped cleanly rather than expanding to 99999px!
        const auto& ttCalloutState = TimedTooltip::GetTooltipStateMap().at(ttCalloutId);
        IMGEE_TEST_CHECK(ttCalloutState.perfect_size.x > 40.0f && ttCalloutState.perfect_size.x < 340.0f);

        snap.VerifyBalanced("Wave 1B Blockquote & Callout Torture Render");

        // Verify ImDrawList CmdBuffer sequential IdxOffset integrity after nested underlay rotations!
        ImDrawList* dl = ImGui::GetWindowDrawList();
        IMGEE_TEST_CHECK(dl != nullptr && dl->CmdBuffer.Size > 0);
        unsigned int expectedIdxOffset = 0;
        for (int ci = 0; ci < dl->CmdBuffer.Size; ++ci) {
            IMGEE_TEST_CHECK(dl->CmdBuffer[ci].IdxOffset == expectedIdxOffset);
            expectedIdxOffset += dl->CmdBuffer[ci].ElemCount;
        }
        IMGEE_TEST_CHECK(expectedIdxOffset == static_cast<unsigned int>(dl->IdxBuffer.Size));

        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();
    }

    // -------------------------------------------------------------------------
    // Wave 1 Peer-Review Regression Suite (Multi-Table grip_id Isolation,
    // FontWindowScale 1.5x Zoom Parity & Cache Invalidation, and Fence/Backtick-
    // Aware Raw Container Scanning)
    // -------------------------------------------------------------------------
    {
        // 1. Multi-table right-edge grip_id isolation in the same window:
        //    Hovering Table 1's right-edge resize grip across hover_delay_cycles
        //    must display Table 1's tooltip without Table 2 resetting hover_cycles!
        const std::string twoTablesMd =
            "| Sys A | Val A |\n"
            "| :--- | ---: |\n"
            "| N1 | 94% |\n"
            "<!-- table-preset: width=200 -->\n\n"
            "| Sys B | Val B |\n"
            "| :--- | ---: |\n"
            "| EGT | 680C |\n"
            "<!-- table-preset: width=280 -->\n";

        TimedTooltip::ClearActiveTooltip();
        ImVec2 table1GripPos(0.0f, 0.0f);

        // Warm-up layout pass to resolve exact OuterRect.Max.x of Table 1:
        std::vector<ImGuiID> gripIdsSeen;
        {
            ImGui::MarkdownConfig idProbeCfg;
            idProbeCfg.userData = &gripIdsSeen;
            idProbeCfg.tableTooltipCallback = [](ImGuiID id, bool, const char* txt, void* ud) {
                if (txt && std::string(txt).find("Drag to resize table width") == 0) {
                    static_cast<std::vector<ImGuiID>*>(ud)->push_back(id);
                }
            };
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f));
            ImGui::SetNextWindowSize(ImVec2(640.0f, 480.0f));
            ImGui::Begin("TwoTableGripWindow", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings);
            ImVec2 startCursor = ImGui::GetCursorScreenPos();
            table1GripPos = ImVec2(startCursor.x + 200.0f * ImGui::GetVisualScale(), startCursor.y + 14.0f);
            MD::Text(twoTablesMd, &idProbeCfg);
            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        }
        IMGEE_TEST_CHECK(gripIdsSeen.size() == 2 && gripIdsSeen[0] != gripIdsSeen[1]);

        const ImGuiID table1GripId = gripIdsSeen[0];
        const ImGuiID table2GripId = gripIdsSeen[1];
        const int delayFrames = TimedTooltip::GetCurrentTooltipConfig().hover_delay_cycles;

        ImGuiID activeIdInsideWin = 0;
        for (int f = 0; f < delayFrames + 3; ++f) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
            io.AddMousePosEvent(table1GripPos.x, table1GripPos.y);
            io.AddMouseButtonEvent(0, false);
#else
            io.MousePos = table1GripPos;
            io.MouseDown[0] = false;
#endif
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f));
            ImGui::SetNextWindowSize(ImVec2(640.0f, 480.0f));
            ImGui::Begin("TwoTableGripWindow", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings);
            MD::Text(twoTablesMd); // Uses live TimedTooltip bridge
            activeIdInsideWin = TimedTooltip::GetActiveTooltipID();
            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        }

        const auto& ttMapAfterTables = TimedTooltip::GetTooltipStateMap();
        IMGEE_TEST_CHECK(activeIdInsideWin == table1GripId);
        IMGEE_TEST_CHECK(ttMapAfterTables.at(table1GripId).is_displayed);
        IMGEE_TEST_CHECK(ttMapAfterTables.at(table1GripId).hover_cycles >= delayFrames);
        IMGEE_TEST_CHECK(!ttMapAfterTables.at(table2GripId).is_displayed);
        TimedTooltip::ClearActiveTooltip();

        // 2. FontWindowScale 1.5x zoom check (no zoom^2!) & perfect_size zoom invalidation:
        ImGui::SetFontRole(ImGui::ImFontRole::Regular, atlasFonts.baseline14);
        ImGui::SetFontRole(ImGui::ImFontRole::Bold, atlasFonts.baseline14);

        TimedTooltip::TooltipConfig linearZoomCfg = TimedTooltip::GetConfig();
        linearZoomCfg.font_scale_policy = TimedTooltip::TooltipFontScale_LinearInherit;
        linearZoomCfg.hover_delay_cycles = 6;

        const ImGuiID idZoomTxt = 0x77110001u;
        const ImGuiID idZoomMd  = 0x77110002u;
        const ImGuiID idZoomRaw = 0x77110003u;

        // Pass A: Measure at 1.0x window zoom
        ImGui::NewFrame();
        ImGui::Begin("ZoomScaleRegressionWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        ImGui::ImGeeCompat::PushFont(atlasFonts.baseline14);
        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
        IMGEE_TEST_CHECK(std::abs(TimedTooltip::GetActiveFontScale(&linearZoomCfg) - 1.0f) < 0.001f);

        TimedTooltip::GetTooltipStateMap()[idZoomTxt].manual_trigger = true;
        (void)TimedTooltip::TextProxy(idZoomTxt, true, &linearZoomCfg, "%s", "Zoomed stationary tooltip measurement.");
        TimedTooltip::ClearActiveTooltip();
        ImGui::PopFont();
        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();

        ImGui::NewFrame();
        ImGui::Begin("ZoomScaleRegressionWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        ImGui::ImGeeCompat::PushFont(atlasFonts.baseline14);
        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
        TimedTooltip::GetTooltipStateMap()[idZoomMd].manual_trigger = true;
        (void)TimedTooltip::TextMDProxy(idZoomMd, true, &linearZoomCfg, "%s", "Zoomed **Markdown** stationary tooltip.");
        TimedTooltip::ClearActiveTooltip();
        (void)TimedTooltip::BeginStationaryTooltipProxy(idZoomRaw, false, &linearZoomCfg);
        TimedTooltip::GetTooltipStateMap()[idZoomRaw].perfect_size = ImVec2(120.0f, 24.0f);
        ImGui::PopFont();
        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();

        const ImVec2 szTxt1x = TimedTooltip::GetTooltipStateMap().at(idZoomTxt).perfect_size;
        const ImVec2 szMd1x  = TimedTooltip::GetTooltipStateMap().at(idZoomMd).perfect_size;
        IMGEE_TEST_CHECK(szTxt1x.x > 0.0f && szMd1x.x > 0.0f);

        // Pass B: Zoom window to 1.5x -- verify scale is 1.5f (NOT 2.25f!) both with baseline14
        //         and inside a caller PushFont(compact12) scope, and verify perfect_size re-measures!
        ImGui::NewFrame();
        ImGui::Begin("ZoomScaleRegressionWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        ImGui::ImGeeCompat::PushFont(atlasFonts.baseline14);
        ImGui::ImGeeCompat::SetWindowFontScale(1.5f);

        const float scaleAt15x = TimedTooltip::GetActiveFontScale(&linearZoomCfg);
        IMGEE_TEST_CHECK(std::abs(scaleAt15x - 1.5f) < 0.001f);

        ImGui::ImGeeCompat::PushFont(atlasFonts.compact12);
        const float scaleAt15xInCompact12 = TimedTooltip::GetActiveFontScale(&linearZoomCfg);
        IMGEE_TEST_CHECK(std::abs(scaleAt15xInCompact12 - 1.5f) < 0.001f);
        TimedTooltip::GetTooltipStateMap()[idZoomTxt].manual_trigger = true;
        (void)TimedTooltip::TextProxy(idZoomTxt, true, &linearZoomCfg, "%s", "Zoomed stationary tooltip measurement.");
        TimedTooltip::ClearActiveTooltip();
        ImGui::PopFont();

        // Direct BeginStationaryTooltipProxy call must also invalidate stale perfect_size via prev_frame_updated < cur_frame:
        (void)TimedTooltip::BeginStationaryTooltipProxy(idZoomRaw, false, &linearZoomCfg);
        IMGEE_TEST_CHECK(TimedTooltip::GetTooltipStateMap().at(idZoomRaw).perfect_size.x == 0.0f);

        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
        ImGui::PopFont();
        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();

        ImGui::NewFrame();
        ImGui::Begin("ZoomScaleRegressionWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        ImGui::ImGeeCompat::PushFont(atlasFonts.baseline14);
        ImGui::ImGeeCompat::SetWindowFontScale(1.5f);
        TimedTooltip::GetTooltipStateMap()[idZoomMd].manual_trigger = true;
        (void)TimedTooltip::TextMDProxy(idZoomMd, true, &linearZoomCfg, "%s", "Zoomed **Markdown** stationary tooltip.");
        TimedTooltip::ClearActiveTooltip();
        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
        ImGui::PopFont();
        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();

        const ImVec2 szTxt15x = TimedTooltip::GetTooltipStateMap().at(idZoomTxt).perfect_size;
        const ImVec2 szMd15x  = TimedTooltip::GetTooltipStateMap().at(idZoomMd).perfect_size;
        IMGEE_TEST_CHECK(szTxt15x.x > szTxt1x.x * 1.35f && szTxt15x.y > szTxt1x.y * 1.30f);
        IMGEE_TEST_CHECK(szMd15x.x  > szMd1x.x  * 1.35f && szMd15x.y  > szMd1x.y  * 1.30f);

        ImGui::ClearFontRoles();

        // 3. Explicit <callout> containing inline `</callout>` and fenced `</callout>` + `> code`:
        const std::string rawContainerEdgeDoc =
            "<callout type=note>Opening line with inline `</callout>` code span\n"
            "Body line mentioning `` `</callout>` `` inline.\n"
            "```html\n"
            "</callout>\n"
            "> literal code line starting with gt inside fence\n"
            "```\n"
            "> Inner quote still inside explicit callout\n"
            "</callout>\n\n"
            "> Top-level quote after explicit callout\n";

        std::string rawContainerOut;
        bool rawContainerChanged = ImGui::PreprocessMarkdownBlockquotesAndAlerts(
            rawContainerEdgeDoc.c_str(), rawContainerEdgeDoc.size(), rawContainerOut);
        IMGEE_TEST_CHECK(rawContainerChanged);
        // The fenced '> literal code line...' and '> Inner quote...' inside <callout> must NOT be rewritten on outer pass!
        IMGEE_TEST_CHECK(rawContainerOut.find("```html\n</callout>\n> literal code line starting with gt inside fence\n```") != std::string::npos);
        IMGEE_TEST_CHECK(rawContainerOut.find("> Inner quote still inside explicit callout\n</callout>") != std::string::npos);
        // Meanwhile, the trailing top-level quote after </callout> MUST be rewritten into <blockquote>!
        IMGEE_TEST_CHECK(rawContainerOut.find("<blockquote>\nTop-level quote after explicit callout\n</blockquote>") != std::string::npos);

        ImGui::NewFrame();
        ImGui::Begin("RawContainerEdgeWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        StackSnapshot edgeSnap = StackSnapshot::Capture();
        MD::TextWrapped(rawContainerEdgeDoc);
        edgeSnap.VerifyBalanced("RawContainerEdgeWin");
        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();
    }

    // Verify HostBackend callbacks actually resolved named textures and uploaded our initial disk PNG
    IMGEE_TEST_CHECK(gpuState.namedLookups >= 2);
    IMGEE_TEST_CHECK(gpuState.createdCount == 1);
    IMGEE_TEST_CHECK(gpuState.deletedCount == 0);

    // =========================================================================
    // Wave 2 Regression Tests:
    //  0) Quoted code fences inside > [!TIP] callouts (quote_in_fence)
    //  1) MeasureMarkdownLineWidth & <center> zoom + image + link measurement
    //  2) =68% center / align=right horizontal positioning + pixel zoom + nozoom
    //  3) Figure captions + multi-image same-context lightbox (Esc / [X] / backdrop)
    //  4) MarkdownConfig::baseDir images/ & ../images/ fallback + '..' guard
    //  5) BeginZoomedViewport / EndZoomedViewport 1.0x chrome + Nx content zoom
    // =========================================================================
    {
        // 0. Quoted code fence inside > [!TIP] callout must NOT split callout on > [!WARNING]:
        const std::string quotedFenceAlertDoc =
            "> [!TIP]\n"
            "> Example alert syntax inside a quoted code block:\n"
            "> ~~~markdown\n"
            "> [!WARNING]\n"
            "> Watch out for hydraulic pressure!\n"
            "> ~~~\n"
            "> Still inside the outer TIP callout.\n";

        std::string quotedFenceOut;
        const bool qfChanged = ImGui::PreprocessMarkdownBlockquotesAndAlerts(
            quotedFenceAlertDoc.c_str(), quotedFenceAlertDoc.size(), quotedFenceOut);
        IMGEE_TEST_CHECK(qfChanged);
        IMGEE_TEST_CHECK(quotedFenceOut.find("<callout type=tip>") != std::string::npos);
        IMGEE_TEST_CHECK(quotedFenceOut.find("<callout type=warning>") == std::string::npos);
        IMGEE_TEST_CHECK(quotedFenceOut.find("~~~markdown\n[!WARNING]\nWatch out for hydraulic pressure!\n~~~") != std::string::npos);
        IMGEE_TEST_CHECK(quotedFenceOut.find("Still inside the outer TIP callout.\n</callout>") != std::string::npos);

        // 1 & 2. MeasureMarkdownLineWidth zoom scaling, [label](url), <center>![Alt](<img =68%>)>,
        //        =68% center / align=right positioning, pixel-image zoom scaling, and nozoom:
        float measuredText1x = 0.0f;
        float measuredText15x = 0.0f;
        float measuredLinkLabelOnly = 0.0f;
        float measuredPlainLabel = 0.0f;

        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(820.0f, 640.0f), ImGuiCond_Always);
        ImGui::Begin("Wave2ImageAlignWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
        StackSnapshot w2Snap = StackSnapshot::Capture();

        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
        measuredText1x = ImGui::MeasureMarkdownLineWidth("Centered **Flight** Advisory", 28, &mdCfg);
        measuredPlainLabel = ImGui::MeasureMarkdownLineWidth("Visible **Link** Label", 22, &mdCfg);
        measuredLinkLabelOnly = ImGui::MeasureMarkdownLineWidth(
            "[Visible **Link** Label](https://example.com/very/long/unrendered/url/path/that/must/not/inflate/width)",
            103, &mdCfg);
        IMGEE_TEST_CHECK(measuredText1x > 40.0f);
        IMGEE_TEST_CHECK(std::fabs(measuredLinkLabelOnly - measuredPlainLabel) <= 1.5f);

        const float fullAvailW = ImGui::GetContentRegionAvail().x;
        const float leftMarginScreenX = ImGui::GetCursorScreenPos().x;
        IMGEE_TEST_CHECK(fullAvailW > 500.0f);

        // Measure ![Alt](<test_logo =68%>) directly:
        const std::string pctImgMd = "![Alt](<test_logo =68%>)";
        const float measuredImg68 = ImGui::MeasureMarkdownLineWidth(pctImgMd.c_str(), pctImgMd.size(), &mdCfg);
        const float expectedW68 = std::round(fullAvailW * 0.68f);
        IMGEE_TEST_CHECK(std::fabs(measuredImg68 - expectedW68) <= 1.0f);

        // Render <center>![Alt](<test_logo =68%>)</center> at 1.0x -> must stay 0.68 * fullAvailW (no post-offset shrinkage!):
        MD::Text("<center>![Alt](<test_logo =68%>)</center>", &mdCfg);
        ImVec2 imgMin, imgMax;
        ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
        IMGEE_TEST_CHECK(std::fabs((imgMax.x - imgMin.x) - expectedW68) <= 1.5f);
        IMGEE_TEST_CHECK(std::fabs((imgMin.x - leftMarginScreenX) - (fullAvailW - expectedW68) * 0.5f) <= 2.0f);

        // Render inline =68% center modifier:
        MD::Text("![Alt](<test_logo =68% center>)", &mdCfg);
        ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
        IMGEE_TEST_CHECK(std::fabs((imgMax.x - imgMin.x) - expectedW68) <= 1.5f);
        IMGEE_TEST_CHECK(std::fabs((imgMin.x - leftMarginScreenX) - std::round((fullAvailW - expectedW68) * 0.5f)) <= 1.5f);

        // Render Pandoc {width=68% align=right} modifier:
        MD::Text("![Alt](test_logo){width=68% align=right}", &mdCfg);
        ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
        IMGEE_TEST_CHECK(std::fabs((imgMax.x - imgMin.x) - expectedW68) <= 1.5f);
        IMGEE_TEST_CHECK(std::fabs((imgMin.x - leftMarginScreenX) - std::round(fullAvailW - expectedW68)) <= 1.5f);

        // Pixel-sized image at 1.0x vs 1.5x zoom vs nozoom:
        MD::Text("![Px](<test_logo =100x50>)", &mdCfg);
        ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
        IMGEE_TEST_CHECK(std::fabs((imgMax.x - imgMin.x) - 100.0f) <= 0.5f);
        IMGEE_TEST_CHECK(std::fabs((imgMax.y - imgMin.y) - 50.0f) <= 0.5f);

        ImGui::ImGeeCompat::SetWindowFontScale(1.5f);
        measuredText15x = ImGui::MeasureMarkdownLineWidth("Centered **Flight** Advisory", 28, &mdCfg);
        IMGEE_TEST_CHECK(std::fabs(measuredText15x - measuredText1x * 1.5f) <= 3.0f);

        // <center>![Alt](<test_logo =68%>)</center> under 1.5x window zoom:
        MD::Text("<center>![Alt](<test_logo =68%>)</center>", &mdCfg);
        ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
        IMGEE_TEST_CHECK(std::fabs((imgMax.x - imgMin.x) - expectedW68) <= 1.5f);
        IMGEE_TEST_CHECK(std::fabs((imgMin.x - leftMarginScreenX) - (fullAvailW - expectedW68) * 0.5f) <= 2.0f);

        // Pixel image scales 1.5x with active zoom:
        MD::Text("![PxZoom](<test_logo =100x50>)", &mdCfg);
        ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
        IMGEE_TEST_CHECK(std::fabs((imgMax.x - imgMin.x) - 150.0f) <= 1.0f);
        IMGEE_TEST_CHECK(std::fabs((imgMax.y - imgMin.y) - 75.0f) <= 1.0f);

        // Opt-out nozoom / scale=fixed stays strict 1:1 100x50 even at 1.5x zoom:
        MD::Text("![PxFixed](<test_logo =100x50 nozoom>)", &mdCfg);
        ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
        IMGEE_TEST_CHECK(std::fabs((imgMax.x - imgMin.x) - 100.0f) <= 0.5f);
        IMGEE_TEST_CHECK(std::fabs((imgMax.y - imgMin.y) - 50.0f) <= 0.5f);

        MD::Text("![PxFixedAttr](test_logo){width=100 height=50 scale=fixed}", &mdCfg);
        ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
        IMGEE_TEST_CHECK(std::fabs((imgMax.x - imgMin.x) - 100.0f) <= 0.5f);
        IMGEE_TEST_CHECK(std::fabs((imgMax.y - imgMin.y) - 50.0f) <= 0.5f);

        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);

        // 3a. Centered figure captions beneath centered & right-aligned images + nocaption:
        MD::Text("![Figure 1: **AFDS** Mode Panel](<test_logo =50% center caption>)", &mdCfg);
        ImVec2 capMin, capMax;
        ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
        ImGui::GetLastMarkdownCaptionRect(&capMin, &capMax);
        const float imgCenter = (imgMin.x + imgMax.x) * 0.5f;
        const float capCenter = (capMin.x + capMax.x) * 0.5f;
        IMGEE_TEST_CHECK(capMax.x > capMin.x);
        IMGEE_TEST_CHECK(capMin.y >= imgMax.y);
        IMGEE_TEST_CHECK(std::fabs(capCenter - imgCenter) <= 2.5f);

        // Right-aligned image with custom caption="...":
        MD::Text("![Raw Alt](test_logo){width=40% align=right caption=\"Custom *italic* `NAV1` caption\"}", &mdCfg);
        ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
        ImGui::GetLastMarkdownCaptionRect(&capMin, &capMax);
        IMGEE_TEST_CHECK(std::fabs(((capMin.x + capMax.x) * 0.5f) - ((imgMin.x + imgMax.x) * 0.5f)) <= 2.5f);
        IMGEE_TEST_CHECK(capMin.x > leftMarginScreenX + 100.0f); // Not stuck at left margin!

        // Global showImageCaptions = true with per-image nocaption suppression:
        ImGui::MarkdownConfig globalCapCfg = mdCfg;
        globalCapCfg.showImageCaptions = true;
        ImVec2 prevCapMin = capMin;
        MD::Text("![Suppressed Alt](<test_logo =80x40 nocaption>)", &globalCapCfg);
        ImVec2 afterNoCapMin, afterNoCapMax;
        ImGui::GetLastMarkdownCaptionRect(&afterNoCapMin, &afterNoCapMax);
        IMGEE_TEST_CHECK(afterNoCapMin.x == prevCapMin.x && afterNoCapMin.y == prevCapMin.y); // No new caption emitted!

        w2Snap.VerifyBalanced("Wave2ImageAlignWin");
        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();

        // 3b. Multi-Image Same-Context Lightbox: hover Hand cursor, open/dismiss (Esc, [X], backdrop), & ID isolation:
        const std::string twoLightboxDoc =
            "![Primary PFD](test_logo){width=120 height=80 lightbox}\n\n"
            "![Secondary MFD](test_logo){width=120 height=80 align=right lightbox caption=\"**MFD** Map\"}\n";

        auto setMouseAndButton = [&](float mx, float my, bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
            io.AddMousePosEvent(mx, my);
            io.AddMouseButtonEvent(0, down);
#else
            io.MousePos = ImVec2(mx, my);
            io.MouseDown[0] = down;
#endif
        };

        auto setEscapeKey = [&](bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
            io.AddKeyEvent(ImGuiKey_Escape, down);
#else
            io.KeyMap[ImGuiKey_Escape] = 27;
            io.KeysDown[27] = down;
#endif
        };

        // Pass A: Discover exact screen rects of image #1 and image #2
        ImVec2 thumb1Center(0.0f, 0.0f), thumb2Center(0.0f, 0.0f);
        setMouseAndButton(5.0f, 5.0f, false);
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(760.0f, 520.0f), ImGuiCond_Always);
        ImGui::Begin("Wave2LightboxHostWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        MD::Text("![Primary PFD](test_logo){width=120 height=80 lightbox}", &mdCfg);
        ImVec2 r1Min, r1Max;
        ImGui::GetLastMarkdownImageRect(&r1Min, &r1Max);
        thumb1Center = ImVec2((r1Min.x + r1Max.x) * 0.5f, (r1Min.y + r1Max.y) * 0.5f);
        MD::Text("![Secondary MFD](test_logo){width=120 height=80 align=right lightbox caption=\"**MFD** Map\"}", &mdCfg);
        ImVec2 r2Min, r2Max;
        ImGui::GetLastMarkdownImageRect(&r2Min, &r2Max);
        thumb2Center = ImVec2((r2Min.x + r2Max.x) * 0.5f, (r2Min.y + r2Max.y) * 0.5f);
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());
        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();

        auto renderLightboxHostFrame = [&](ImGuiMouseCursor* outCursor = nullptr) {
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(760.0f, 520.0f), ImGuiCond_Always);
            ImGui::Begin("Wave2LightboxHostWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
            StackSnapshot lbSnap = StackSnapshot::Capture();
            MD::Text(twoLightboxDoc, &mdCfg);
            if (outCursor) *outCursor = ImGui::GetMouseCursor();
            lbSnap.VerifyBalanced("Wave2LightboxHostWin");
            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        };

        // Pass B: Hover thumbnail #1 -> Hand cursor affordance, then click + release to open Lightbox #1
        ImGuiMouseCursor hoveredCursor = ImGuiMouseCursor_Arrow;
        setMouseAndButton(thumb1Center.x, thumb1Center.y, false);
        renderLightboxHostFrame(&hoveredCursor);
        IMGEE_TEST_CHECK(hoveredCursor == ImGuiMouseCursor_Hand);
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());

        setMouseAndButton(thumb1Center.x, thumb1Center.y, true);
        renderLightboxHostFrame();
        setMouseAndButton(thumb1Center.x, thumb1Center.y, false);
        renderLightboxHostFrame();
        IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());
        const ImGuiID lbId1 = ImGui::GetActiveMarkdownLightboxID();
        IMGEE_TEST_CHECK(lbId1 != 0);

        // Verify enlarged lightbox image is clamped strictly inside host window [30..790, 30..550]:
        ImVec2 lbImgMin, lbImgMax;
        ImGui::GetActiveMarkdownLightboxImageRect(&lbImgMin, &lbImgMax);
        IMGEE_TEST_CHECK(lbImgMin.x >= 30.0f && lbImgMax.x <= 790.0f);
        IMGEE_TEST_CHECK(lbImgMin.y >= 30.0f && lbImgMax.y <= 550.0f);

        // Dismiss Lightbox #1 via Escape key:
        setEscapeKey(true);
        renderLightboxHostFrame();
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());
        setEscapeKey(false);
        renderLightboxHostFrame();

        // Pass C: Click + release thumbnail #2 -> opens Lightbox #2 with a DISTINCT salted popup ID!
        setMouseAndButton(thumb2Center.x, thumb2Center.y, false);
        renderLightboxHostFrame();
        setMouseAndButton(thumb2Center.x, thumb2Center.y, true);
        renderLightboxHostFrame();
        setMouseAndButton(thumb2Center.x, thumb2Center.y, false);
        renderLightboxHostFrame();
        IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());
        const ImGuiID lbId2 = ImGui::GetActiveMarkdownLightboxID();
        IMGEE_TEST_CHECK(lbId2 != 0 && lbId2 != lbId1);

        // Dismiss Lightbox #2 via [X] close button:
        ImVec2 closeMin, closeMax;
        ImGui::GetActiveMarkdownLightboxCloseRect(&closeMin, &closeMax);
        const ImVec2 closeCenter((closeMin.x + closeMax.x) * 0.5f, (closeMin.y + closeMax.y) * 0.5f);
        setMouseAndButton(closeCenter.x, closeCenter.y, false);
        renderLightboxHostFrame(&hoveredCursor);
        IMGEE_TEST_CHECK(hoveredCursor == ImGuiMouseCursor_Hand);
        setMouseAndButton(closeCenter.x, closeCenter.y, true);
        renderLightboxHostFrame();
        setMouseAndButton(closeCenter.x, closeCenter.y, false);
        renderLightboxHostFrame();
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());

        // Pass D: Re-open Lightbox #1 and dismiss by clicking + releasing dimmed backdrop outside enlarged image:
        setMouseAndButton(thumb1Center.x, thumb1Center.y, false);
        renderLightboxHostFrame();
        setMouseAndButton(thumb1Center.x, thumb1Center.y, true);
        renderLightboxHostFrame();
        setMouseAndButton(thumb1Center.x, thumb1Center.y, false);
        renderLightboxHostFrame();
        IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());

        // Press top-left corner of host backdrop: stays open while held, closes cleanly on mouse-release:
        setMouseAndButton(45.0f, 80.0f, true);
        renderLightboxHostFrame();
        IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());
        setMouseAndButton(45.0f, 80.0f, false);
        renderLightboxHostFrame();
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());

        // Pass E: Multi-frame held backdrop click-and-release directly over thumb1Center (and over an
        // underlying button/link) closes cleanly on release and NEVER re-opens or bleeds through!
        bool underlyingBtnTriggered = false;
        int underlyingLinkHits = 0;
        ImGui::MarkdownConfig bleedTestCfg = mdCfg;
        bleedTestCfg.userData = &underlyingLinkHits;
        bleedTestCfg.linkCallback = [](ImGui::MarkdownLinkCallbackData d) {
            if (d.userData) {
                *static_cast<int*>(d.userData) += 1;
            }
        };

        ImVec2 bleedBtnCenter(0.0f, 0.0f);
        ImVec2 bleedLinkCenter(0.0f, 0.0f);
        auto renderBleedTestFrame = [&]() {
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(760.0f, 520.0f), ImGuiCond_Always);
            ImGui::Begin("Wave2LightboxHostWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
            MD::Text(twoLightboxDoc, &bleedTestCfg);
            ImGui::SetCursorScreenPos(ImVec2(48.0f, 220.0f));
            if (ImGui::Button("UnderlyingCockpitAction", ImVec2(150.0f, 28.0f))) {
                underlyingBtnTriggered = true;
            }
            const ImVec2 bMin = ImGui::GetItemRectMin();
            const ImVec2 bMax = ImGui::GetItemRectMax();
            bleedBtnCenter = ImVec2((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);

            ImGui::SetCursorScreenPos(ImVec2(48.0f, 265.0f));
            MD::Text("[UnderlyingChecklistLink](https://example.invalid/checklist)", &bleedTestCfg);
            const ImVec2 lMin = ImGui::GetItemRectMin();
            const ImVec2 lMax = ImGui::GetItemRectMax();
            bleedLinkCenter = ImVec2((lMin.x + lMax.x) * 0.5f, (lMin.y + lMax.y) * 0.5f);
            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        };

        // 1. Orphan mouse-release over thumb1Center (mouse pressed elsewhere, released over thumb1Center)
        //    must NOT open Lightbox #1 because clickable thumbnails require matched ButtonBehavior ActiveId:
        setMouseAndButton(45.0f, 480.0f, true);
        renderBleedTestFrame();
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());
        setMouseAndButton(thumb1Center.x, thumb1Center.y, false);
        renderBleedTestFrame();
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());

        // 2. Open Lightbox #1 properly with matched press + release on thumb1Center:
        setMouseAndButton(thumb1Center.x, thumb1Center.y, true);
        renderBleedTestFrame();
        setMouseAndButton(thumb1Center.x, thumb1Center.y, false);
        renderBleedTestFrame();
        IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());
        ImGui::GetActiveMarkdownLightboxImageRect(&lbImgMin, &lbImgMax);
        // Confirm thumb1Center lies in the dimmed backdrop outside the centered enlarged image:
        IMGEE_TEST_CHECK(thumb1Center.x < lbImgMin.x - 10.0f);

        // 3. Press down on backdrop directly at thumb1Center, hold across 4 frames, then release:
        for (int holdFrame = 0; holdFrame < 4; ++holdFrame) {
            setMouseAndButton(thumb1Center.x, thumb1Center.y, true);
            renderBleedTestFrame();
            IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());
        }
        setMouseAndButton(thumb1Center.x, thumb1Center.y, false);
        renderBleedTestFrame();
        // Must close cleanly on the release frame and stay closed on subsequent hover frames!
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());
        renderBleedTestFrame();
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());

        // 4. Re-open Lightbox #1, hold & release over underlying button AND over underlying Markdown link:
        setMouseAndButton(thumb1Center.x, thumb1Center.y, true);
        renderBleedTestFrame();
        setMouseAndButton(thumb1Center.x, thumb1Center.y, false);
        renderBleedTestFrame();
        IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());
        IMGEE_TEST_CHECK(bleedBtnCenter.x < lbImgMin.x - 10.0f);

        setMouseAndButton(bleedBtnCenter.x, bleedBtnCenter.y, true);
        renderBleedTestFrame();
        renderBleedTestFrame();
        IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());
        setMouseAndButton(bleedBtnCenter.x, bleedBtnCenter.y, false);
        renderBleedTestFrame();
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());
        IMGEE_TEST_CHECK(!underlyingBtnTriggered);

        setMouseAndButton(thumb1Center.x, thumb1Center.y, true);
        renderBleedTestFrame();
        setMouseAndButton(thumb1Center.x, thumb1Center.y, false);
        renderBleedTestFrame();
        IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());
        IMGEE_TEST_CHECK(bleedLinkCenter.x < lbImgMin.x - 10.0f);

        setMouseAndButton(bleedLinkCenter.x, bleedLinkCenter.y, true);
        renderBleedTestFrame();
        renderBleedTestFrame();
        setMouseAndButton(bleedLinkCenter.x, bleedLinkCenter.y, false);
        renderBleedTestFrame();
        IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());
        IMGEE_TEST_CHECK(underlyingLinkHits == 0);

        // Pass F: Multi-line lightbox caption renders with high-contrast backing plate strictly inside
        // host_min..host_max and strictly below the enlarged image (zero overlap):
        {
            const std::string multiLineCaptionDoc =
                "![Overhead Bus Schematic](test_logo){width=120 height=90 lightbox caption=\""
                "**Electrical Bus Tie Overview:** Essential AC Bus 1 and Essential DC Bus 2 automatically "
                "transfer to the standby inverter and emergency ram air turbine generator whenever dual "
                "integrated drive generators drop offline during flight deck abnormal procedures, maintaining "
                "continuous attitude heading reference and flight director instrumentation across all phases.\"}";

            ImVec2 mlThumbCenter(0.0f, 0.0f);
            auto renderMultiLineCaptionLightbox = [&](bool captureThumb = false) {
                ImGui::NewFrame();
                ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(460.0f, 360.0f), ImGuiCond_Always);
                ImGui::Begin("Wave2MultiLineCaptionLbWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                MD::TextWrapped(multiLineCaptionDoc, &mdCfg);
                if (captureThumb) {
                    ImVec2 mMin, mMax;
                    ImGui::GetLastMarkdownImageRect(&mMin, &mMax);
                    mlThumbCenter = ImVec2((mMin.x + mMax.x) * 0.5f, (mMin.y + mMax.y) * 0.5f);
                }
                ImGui::End();
                ImGui::Render();
                CompleteHeadlessRenderTextures();
            };

            setMouseAndButton(5.0f, 5.0f, false);
            renderMultiLineCaptionLightbox(true);

            setMouseAndButton(mlThumbCenter.x, mlThumbCenter.y, false);
            renderMultiLineCaptionLightbox();
            setMouseAndButton(mlThumbCenter.x, mlThumbCenter.y, true);
            renderMultiLineCaptionLightbox();
            setMouseAndButton(mlThumbCenter.x, mlThumbCenter.y, false);
            renderMultiLineCaptionLightbox();
            IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());

            auto verifyPlateAndVertices = [&]() {
                ImVec2 mlImgMin, mlImgMax, mlPlateMin, mlPlateMax;
                ImGui::GetActiveMarkdownLightboxImageRect(&mlImgMin, &mlImgMax);
                const bool hasPlate = ImGui::GetActiveMarkdownLightboxCaptionPlateRect(&mlPlateMin, &mlPlateMax);
                IMGEE_TEST_CHECK(hasPlate);

                // Backing plate must sit strictly inside host window [40..500, 40..400] and strictly below image:
                IMGEE_TEST_CHECK(mlPlateMin.x >= 40.0f && mlPlateMax.x <= 500.0f);
                IMGEE_TEST_CHECK(mlPlateMin.y >= 40.0f && mlPlateMax.y <= 400.0f);
                IMGEE_TEST_CHECK(mlPlateMin.y >= mlImgMax.y + 4.0f);
                // Multi-line caption must measure >= 3 text lines + vertical plate padding:
                IMGEE_TEST_CHECK((mlPlateMax.y - mlPlateMin.y) >= ImGui::GetTextLineHeight() * 3.0f + 8.0f);

                // Verify backing plate fill vertices exist in DrawData and match mlPlateMin..mlPlateMax:
                const ImDrawData* dd = ImGui::GetDrawData();
                IMGEE_TEST_CHECK(dd != nullptr);
                const ImU32 expectedPlateFill = IM_COL32(10, 14, 22, 245);
                bool foundPlateVerts = false;
                ImVec2 vPlateMin(1e9f, 1e9f), vPlateMax(-1e9f, -1e9f);
                for (int n = 0; n < dd->CmdListsCount; ++n) {
                    const ImDrawList* cl = dd->CmdLists[n];
                    for (int vi = 0; vi < cl->VtxBuffer.Size; ++vi) {
                        const ImDrawVert& v = cl->VtxBuffer[vi];
                        if (v.col == expectedPlateFill) {
                            foundPlateVerts = true;
                            if (v.pos.x < vPlateMin.x) vPlateMin.x = v.pos.x;
                            if (v.pos.y < vPlateMin.y) vPlateMin.y = v.pos.y;
                            if (v.pos.x > vPlateMax.x) vPlateMax.x = v.pos.x;
                            if (v.pos.y > vPlateMax.y) vPlateMax.y = v.pos.y;
                        }
                    }
                }
                IMGEE_TEST_CHECK(foundPlateVerts);
                IMGEE_TEST_CHECK(std::fabs(vPlateMin.x - mlPlateMin.x) <= 1.5f);
                IMGEE_TEST_CHECK(std::fabs(vPlateMin.y - mlPlateMin.y) <= 1.5f);
                IMGEE_TEST_CHECK(std::fabs(vPlateMax.x - mlPlateMax.x) <= 1.5f);
                IMGEE_TEST_CHECK(std::fabs(vPlateMax.y - mlPlateMax.y) <= 1.5f);
            };

            // Verify both Frame 1 (cache miss / VtxBuffer placement) AND Frame 2 (cache hit / direct placement):
            verifyPlateAndVertices();
            renderMultiLineCaptionLightbox();
            verifyPlateAndVertices();

            // Verify top-right hover zoom strip sits strictly to the left of [X], mouse-wheel zoom steps & consumes wheel,
            // and 1-click A/B ToggleResetZoom restores 1.0f <-> custom zoom without closing the lightbox:
            {
                const auto& lbTelem = ImGui::MarkdownDetail::GetLightboxTelemetryState();
                const ImVec2 lbImgCenter(
                    (lbTelem.lightboxImageMin.x + lbTelem.lightboxImageMax.x) * 0.5f,
                    (lbTelem.lightboxImageMin.y + lbTelem.lightboxImageMax.y) * 0.5f);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                io.AddMousePosEvent(lbImgCenter.x, lbImgCenter.y);
#else
                io.MousePos = lbImgCenter;
#endif
                renderMultiLineCaptionLightbox();
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                io.AddMouseWheelEvent(0.0f, 3.0f);
#else
                io.MouseWheel = 3.0f;
#endif
                renderMultiLineCaptionLightbox();
                IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());
                IMGEE_TEST_CHECK(lbTelem.zoomStripMax.x > lbTelem.zoomStripMin.x);
                IMGEE_TEST_CHECK(lbTelem.zoomStripMax.x <= lbTelem.closeButtonMin.x);
                IMGEE_TEST_CHECK(std::fabs(lbTelem.lightboxZoom - 1.30f) <= 0.01f);

                // Verify A/B zoom reset/restore state machine:
                auto& lbView = ImGui::MarkdownDetail::GetLightboxViewState();
                IMGEE_TEST_CHECK(lbView.ToggleResetZoom());
                IMGEE_TEST_CHECK(std::fabs(lbView.zoom - 1.0f) <= 0.005f);
                IMGEE_TEST_CHECK(lbView.ToggleResetZoom());
                IMGEE_TEST_CHECK(std::fabs(lbView.zoom - 1.30f) <= 0.01f);
                lbView.ToggleResetZoom();
            }

            // Cleanly close via Escape:
            setEscapeKey(true);
            renderMultiLineCaptionLightbox();
            IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());
            setEscapeKey(false);
            renderMultiLineCaptionLightbox();
        }

        // 4. MarkdownConfig::baseDir subfolder (images/) & parent (../, ../images/) lookup + '..' guard:
        auto makeDir = [](const char* path) {
#if defined(_WIN32)
            (void)_mkdir(path);
#else
            (void)mkdir(path, 0755);
#endif
        };
        auto rmDir = [](const char* path) {
#if defined(_WIN32)
            (void)_rmdir(path);
#else
            (void)rmdir(path);
#endif
        };

        makeDir("imgee_ci_docroot");
        makeDir("imgee_ci_docroot/docs");
        makeDir("imgee_ci_docroot/docs/images");
        makeDir("imgee_ci_docroot/images");

        const std::string subImgPath = "imgee_ci_docroot/docs/images/sub_diagram.png";
        const std::string parentSibImgPath = "imgee_ci_docroot/images/parent_diagram.png";
        {
            std::ofstream ofs1(subImgPath.c_str(), std::ios::binary | std::ios::trunc);
            IMGEE_TEST_CHECK(ofs1.good());
            ofs1.write(reinterpret_cast<const char*>(kTinyRedPng), static_cast<std::streamsize>(sizeof(kTinyRedPng)));

            std::ofstream ofs2(parentSibImgPath.c_str(), std::ios::binary | std::ios::trunc);
            IMGEE_TEST_CHECK(ofs2.good());
            ofs2.write(reinterpret_cast<const char*>(kTinyRedPng), static_cast<std::streamsize>(sizeof(kTinyRedPng)));
        }

        ImGui::MarkdownConfig docDirCfg = mdCfg;
        docDirCfg.baseDir = "imgee_ci_docroot/docs";
        const int prevCreated = gpuState.createdCount;

        ImGui::NewFrame();
        ImGui::Begin("Wave2BaseDirWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        // Resolves via baseDir + "/images/" + baseName:
        MD::Text("![Sub](sub_diagram.png)", &docDirCfg);
        // Resolves via baseDir + "/../images/" + baseName:
        MD::Text("![ParentSib](parent_diagram.png)", &docDirCfg);
        // '../imgee_ci_test_pixel.png' contains '..': direct baseDir/../imgee_ci_test_pixel.png does NOT exist
        // (it lives at CWD == ../.. from baseDir!), and fallback MUST NOT double-climb '../..' when '..' is present:
        ImGui::MarkdownImageData travCheck;
        {
            struct ScopedCfg {
                const ImGui::MarkdownConfig* prev;
                explicit ScopedCfg(const ImGui::MarkdownConfig* c) : prev(ImGui::GetActiveMarkdownConfig()) { ImGui::GetActiveMarkdownConfig() = c; }
                ~ScopedCfg() { ImGui::GetActiveMarkdownConfig() = prev; }
            } sc(&docDirCfg);
            travCheck = ImGui::MarkdownImageService::DefaultMarkdownImageCallback({ "Trav", 4, "../imgee_ci_test_pixel.png", 26, nullptr, true });
        }
        IMGEE_TEST_CHECK(!travCheck.isValid);
        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();

        IMGEE_TEST_CHECK(gpuState.createdCount == prevCreated + 2);

        std::remove(subImgPath.c_str());
        std::remove(parentSibImgPath.c_str());
        rmDir("imgee_ci_docroot/docs/images");
        rmDir("imgee_ci_docroot/docs");
        rmDir("imgee_ci_docroot/images");
        rmDir("imgee_ci_docroot");

        // 5. Two-Layer Zoomable Viewport (1.0x chrome + Nx zoomed content + opt-in Ctrl+Wheel + A/B reset):
        ImGui::ZoomableViewportState vpState;
        IMGEE_TEST_CHECK(vpState.enable_ctrl_wheel == false);
        IMGEE_TEST_CHECK(vpState.GetZoomPercent() == 100);
        vpState.SetZoom(0.10f);
        IMGEE_TEST_CHECK(std::fabs(vpState.zoom - 0.50f) <= 0.001f);
        vpState.SetZoom(9.00f);
        IMGEE_TEST_CHECK(std::fabs(vpState.zoom - 2.50f) <= 0.001f);
        vpState.SetZoom(1.60f);
        IMGEE_TEST_CHECK(vpState.ToggleResetZoom());
        IMGEE_TEST_CHECK(std::fabs(vpState.zoom - 1.00f) <= 0.001f);
        IMGEE_TEST_CHECK(vpState.ToggleResetZoom());
        IMGEE_TEST_CHECK(std::fabs(vpState.zoom - 1.60f) <= 0.001f);
        ImGui::StepViewportZoom(vpState, -0.10f);
        IMGEE_TEST_CHECK(std::fabs(vpState.zoom - 1.50f) <= 0.001f);

        // Opt in to Ctrl+MouseWheel zoom explicitly and verify 1.0x header/footer isolation + wheel consumption:
        vpState.enable_ctrl_wheel = true;
        float headerFontSz = 0.0f;
        float innerFontSz = 0.0f;
        float footerFontSz = 0.0f;
        for (int pass = 0; pass < 2; ++pass) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
            io.AddMousePosEvent(200.0f, 200.0f);
            io.AddKeyEvent(ImGuiMod_Ctrl, pass == 1);
            if (pass == 1) io.AddMouseWheelEvent(0.0f, 1.0f);
#else
            io.MousePos = ImVec2(200.0f, 200.0f);
            io.KeyCtrl = (pass == 1);
            io.MouseWheel = (pass == 1) ? 1.0f : 0.0f;
#endif
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(600.0f, 420.0f), ImGuiCond_Always);
            ImGui::Begin("Wave2ZoomViewportWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
            StackSnapshot vpSnap = StackSnapshot::Capture();

            headerFontSz = ImGui::GetFontSize();
            ImGui::TextUnformatted("1.0x Header Chrome");
            ImGui::SameLine();
            (void)ImGui::ZoomViewportControls(vpState);

            if (ImGui::BeginZoomedViewport("##DocBody", vpState, ImVec2(0.0f, -30.0f))) {
                if (pass == 1) {
                    // BeginZoomedViewport must zero io.MouseWheel after consuming Ctrl+MouseWheel zoom!
                    IMGEE_TEST_CHECK(std::fabs(ImGui::GetIO().MouseWheel) <= 0.0001f);
                }
                innerFontSz = ImGui::GetFontSize();
                MD::TextWrapped("# Zoomed Document Body\nParagraph scaled cleanly inside child viewport.", &mdCfg);
            }
            ImGui::EndZoomedViewport();

            footerFontSz = ImGui::GetFontSize();
            ImGui::TextDisabled("1.0x Footer Chrome");

            vpSnap.VerifyBalanced("Wave2ZoomViewportWin");
            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        }

        // Ctrl+Wheel (+1 notch == +0.05) stepped 1.50 -> 1.55 inside hovered viewport!
        IMGEE_TEST_CHECK(std::fabs(vpState.zoom - 1.55f) <= 0.001f);
        IMGEE_TEST_CHECK(std::fabs(innerFontSz - headerFontSz * 1.55f) <= 0.5f);
        // Header and footer chrome remain strictly 1.0x!
        IMGEE_TEST_CHECK(std::fabs(footerFontSz - headerFontSz) <= 0.01f);

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
        io.AddKeyEvent(ImGuiMod_Ctrl, false);
        io.AddMouseWheelEvent(0.0f, 0.0f);
#else
        io.KeyCtrl = false;
        io.MouseWheel = 0.0f;
#endif
    }

    // =========================================================================
    // Wave 3 Regression Tests:
    //  0) <img .../> placeholder width parity & images/subdir/foo.png priority
    //  1) float=left mid-paragraph wrap + expansion below maxY
    //  2) float=right (=35%) flush-right placement + right-inset wrap + expansion
    //  3) Short text beside tall float (end-of-scope clearance, <callout>, CalcSize)
    //  4) Explicit <clear/> & <!-- clear --> float clearing + narrow-viewport fallback
    // =========================================================================
    {
        auto makeDir = [](const char* path) {
#if defined(_WIN32)
            (void)_mkdir(path);
#else
            (void)mkdir(path, 0755);
#endif
        };
        auto rmDir = [](const char* path) {
#if defined(_WIN32)
            (void)_rmdir(path);
#else
            (void)rmdir(path);
#endif
        };

        // 0a. <img src="missing_asset.png" /> placeholder width parity with ![Alt](missing_asset.png):
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(640.0f, 480.0f), ImGuiCond_Always);
        ImGui::Begin("Wave3PolishAndFloatsWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
        StackSnapshot w3Snap = StackSnapshot::Capture();

        const char* mdMissing = "![Alt](nonexistent_remote_preview.png)";
        const char* htmlMissing = "<img src=\"nonexistent_remote_preview.png\" />";
        const float wMdPh = ImGui::MeasureMarkdownLineWidth(mdMissing, std::strlen(mdMissing), &mdCfg);
        const float wHtmlPh = ImGui::MeasureMarkdownLineWidth(htmlMissing, std::strlen(htmlMissing), &mdCfg);
        IMGEE_TEST_CHECK(wHtmlPh > 40.0f);
        IMGEE_TEST_CHECK(std::fabs(wHtmlPh - wMdPh) <= 1.0f);

        // 0b. Subpath priority: images/subdir/chart.png (2x1) MUST win over flattened images/chart.png (1x1)!
        makeDir("imgee_ci_subprio");
        makeDir("imgee_ci_subprio/docs");
        makeDir("imgee_ci_subprio/docs/images");
        makeDir("imgee_ci_subprio/docs/images/subdir");
        const std::string flatChartPath = "imgee_ci_subprio/docs/images/chart.png";
        const std::string subChartPath  = "imgee_ci_subprio/docs/images/subdir/chart.png";
        {
            std::ofstream ofsFlat(flatChartPath.c_str(), std::ios::binary | std::ios::trunc);
            IMGEE_TEST_CHECK(ofsFlat.good());
            ofsFlat.write(reinterpret_cast<const char*>(kTinyRedPng), static_cast<std::streamsize>(sizeof(kTinyRedPng)));

            std::ofstream ofsSub(subChartPath.c_str(), std::ios::binary | std::ios::trunc);
            IMGEE_TEST_CHECK(ofsSub.good());
            ofsSub.write(reinterpret_cast<const char*>(kTiny2x1GreenPng), static_cast<std::streamsize>(sizeof(kTiny2x1GreenPng)));
        }

        ImGui::MarkdownConfig subPrioCfg = mdCfg;
        subPrioCfg.baseDir = "imgee_ci_subprio/docs";
        ImGui::MarkdownImageData subResolved;
        {
            struct ScopedCfg {
                const ImGui::MarkdownConfig* prev;
                explicit ScopedCfg(const ImGui::MarkdownConfig* c) : prev(ImGui::GetActiveMarkdownConfig()) { ImGui::GetActiveMarkdownConfig() = c; }
                ~ScopedCfg() { ImGui::GetActiveMarkdownConfig() = prev; }
            } sc(&subPrioCfg);
            subResolved = ImGui::MarkdownImageService::DefaultMarkdownImageCallback({ "Chart", 5, "subdir/chart.png", 16, nullptr, true });
        }
        IMGEE_TEST_CHECK(subResolved.isValid);
        IMGEE_TEST_CHECK(std::fabs(subResolved.native_size.x - 2.0f) <= 0.1f && std::fabs(subResolved.native_size.y - 1.0f) <= 0.1f);

        std::remove(subChartPath.c_str());
        std::remove(flatChartPath.c_str());
        rmDir("imgee_ci_subprio/docs/images/subdir");
        rmDir("imgee_ci_subprio/docs/images");
        rmDir("imgee_ci_subprio/docs");
        rmDir("imgee_ci_subprio");

        // 1. float=left + mid-paragraph expansion once y >= maxY:
        const float baseLeftX = ImGui::GetCursorScreenPos().x;
        const float fullW = ImGui::GetContentRegionAvail().x;
        const std::string floatLeftDoc =
            "![Diagram](<test_logo =120x42 float=left gap=14x4>)\n\n"
            "Autopilot flight director guidance continuously computes lateral roll commands and vertical pitch targets "
            "across climb cruise descent and approach phases while monitoring dual redundant air data inertial reference "
            "channels and autothrottle speed envelope protections throughout every segment of the flight plan.";
        MD::TextWrapped(floatLeftDoc, &mdCfg);

        ImVec2 flMin, flMax;
        ImGui::GetLastMarkdownImageRect(&flMin, &flMax);
        IMGEE_TEST_CHECK(std::fabs(flMin.x - baseLeftX) <= 1.5f);
        IMGEE_TEST_CHECK(std::fabs((flMax.x - flMin.x) - 120.0f) <= 1.0f);
        const float flClearY = flMax.y + 4.0f;

        const auto& leftLines = ImGui::GetLastMarkdownRenderedLines();
        IMGEE_TEST_CHECK(leftLines.size() >= 4);
        bool sawWrappedBesideLeft = false;
        bool sawExpandedBelowLeft = false;
        for (size_t li = 0; li < leftLines.size(); ++li) {
            if (leftLines[li].min.y < flMax.y - 2.0f) {
                sawWrappedBesideLeft = true;
                IMGEE_TEST_CHECK(leftLines[li].min.x >= baseLeftX + 120.0f + 14.0f - 2.0f);
            } else if (leftLines[li].min.y >= flClearY + 1.0f) {
                sawExpandedBelowLeft = true;
                IMGEE_TEST_CHECK(std::fabs(leftLines[li].min.x - baseLeftX) <= 2.0f);
            }
        }
        IMGEE_TEST_CHECK(sawWrappedBesideLeft && sawExpandedBelowLeft);

        // 2. float=right (=35%) flush-right placement + right-inset wrap + expansion below maxY:
        const std::string floatRightDoc =
            "![Panel](<test_logo =35%x42 float=right gap=12x4>)\n\n"
            "Primary hydraulic actuators receive pressurized fluid from engine driven pumps and electric standby pumps "
            "ensuring full aileron elevator and rudder authority during asymmetric thrust or single system degraded "
            "operations all the way down to touchdown rollout and taxiway turnoff.";
        // Note: =35% with explicit height=42 via Pandoc attributes:
        const std::string floatRightAttrDoc =
            "![Panel](test_logo){width=35% height=42 float=right gap=12x4}\n\n"
            "Primary hydraulic actuators receive pressurized fluid from engine driven pumps and electric standby pumps "
            "ensuring full aileron elevator and rudder authority during asymmetric thrust or single system degraded "
            "operations all the way down to touchdown rollout and taxiway turnoff while secondary accumulators maintain "
            "parking brake pressure and nosewheel steering damping across extended gate turnaround operations.";
        (void)floatRightDoc;
        MD::TextWrapped(floatRightAttrDoc, &mdCfg);

        ImVec2 frMin, frMax;
        ImGui::GetLastMarkdownImageRect(&frMin, &frMax);
        const float expectedRightW = std::round(fullW * 0.35f);
        IMGEE_TEST_CHECK(std::fabs((frMax.x - frMin.x) - expectedRightW) <= 1.5f);
        IMGEE_TEST_CHECK(std::fabs(frMin.x - std::round(baseLeftX + fullW - expectedRightW)) <= 2.0f);
        const float frClearY = frMax.y + 4.0f;

        const auto& rightLines = ImGui::GetLastMarkdownRenderedLines();
        IMGEE_TEST_CHECK(rightLines.size() >= 4);
        bool sawWrappedBesideRight = false;
        bool sawExpandedBelowRight = false;
        for (size_t li = 0; li < rightLines.size(); ++li) {
            if (rightLines[li].min.y < frMax.y - 2.0f) {
                sawWrappedBesideRight = true;
                IMGEE_TEST_CHECK(std::fabs(rightLines[li].min.x - baseLeftX) <= 2.0f);
                IMGEE_TEST_CHECK(rightLines[li].max.x <= frMin.x - 12.0f + 2.0f);
            } else if (rightLines[li].min.y >= frClearY + 1.0f) {
                if (rightLines[li].max.x > frMin.x + 40.0f) {
                    sawExpandedBelowRight = true;
                }
            }
        }
        IMGEE_TEST_CHECK(sawWrappedBesideRight && sawExpandedBelowRight);

        // 3. Short text beside a tall floated image:
        //  (a) Top-level end-of-scope clearance prevents overlap with subsequent widgets
        MD::TextWrapped("![Tall](test_logo){width=90 height=160 float=left}\n\nShort caption note.", &mdCfg);
        ImVec2 tallMin, tallMax;
        ImGui::GetLastMarkdownImageRect(&tallMin, &tallMax);
        const float cursorAfterTallFloat = ImGui::GetCursorScreenPos().y;
        IMGEE_TEST_CHECK(cursorAfterTallFloat >= tallMax.y);

        //  (b) Inside <callout type=note>: card group height encompasses full 150px floated image!
        const std::string calloutTallFloatDoc =
            "> [!NOTE]\n"
            "> ![Badge](test_logo){width=80 height=150 float=right}\n"
            "> Brief note beside tall float.\n";
        MD::TextWrapped(calloutTallFloatDoc, &mdCfg);
        const ImVec2 calloutCardSz = ImGui::GetItemRectSize();
        IMGEE_TEST_CHECK(calloutCardSz.y >= 150.0f);

        //  (c) MD::CalcMarkdownSize encompasses full height of a tall floated image:
        const ImVec2 calcFloatSz = MD::CalcMarkdownSize(
            ImGui::GetID("##w3_calc_float"), 0,
            "![TallCalc](test_logo){width=80 height=175 float=left}\n\nOne short line.",
            400.0f, 1.0f, &mdCfg);
        IMGEE_TEST_CHECK(calcFloatSz.y >= 175.0f);

        // 4. Explicit <clear/> and <!-- clear --> advance cursor Y below active floats:
        MD::TextWrapped(
            "![Clr1](test_logo){width=90 height=130 float=left}\n\n"
            "Beside float.\n"
            "<clear/>\n"
            "Line after explicit clear tag.", &mdCfg);
        ImVec2 clrMin, clrMax;
        ImGui::GetLastMarkdownImageRect(&clrMin, &clrMax);
        const auto& clrLines = ImGui::GetLastMarkdownRenderedLines();
        IMGEE_TEST_CHECK(clrLines.size() >= 2);
        IMGEE_TEST_CHECK(clrLines.front().min.y < clrMax.y);
        IMGEE_TEST_CHECK(clrLines.front().min.x >= baseLeftX + 90.0f);
        IMGEE_TEST_CHECK(clrLines.back().min.y >= clrMax.y);
        IMGEE_TEST_CHECK(std::fabs(clrLines.back().min.x - baseLeftX) <= 2.0f);

        MD::TextWrapped(
            "![Clr2](test_logo){width=90 height=120 float=left}\n\n"
            "Beside float two.\n"
            "<!-- clear -->\n"
            "Line after HTML clear comment.", &mdCfg);
        ImGui::GetLastMarkdownImageRect(&clrMin, &clrMax);
        const auto& clrCommentLines = ImGui::GetLastMarkdownRenderedLines();
        IMGEE_TEST_CHECK(clrCommentLines.size() >= 2);
        IMGEE_TEST_CHECK(clrCommentLines.back().min.y >= clrMax.y);
        IMGEE_TEST_CHECK(std::fabs(clrCommentLines.back().min.x - baseLeftX) <= 2.0f);

        w3Snap.VerifyBalanced("Wave3PolishAndFloatsWin");
        ImGui::End();

        // 5. Responsive narrow-viewport fallback: when remaining text width < 90px * scale,
        //    float gracefully falls back to block layout (text renders BELOW image at full width):
        ImGui::SetNextWindowPos(ImVec2(680.0f, 20.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(180.0f, 300.0f), ImGuiCond_Always);
        ImGui::Begin("Wave3NarrowFallbackWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        const float narrowLeftX = ImGui::GetCursorScreenPos().x;
        MD::TextWrapped("![WideInNarrow](test_logo){width=110 height=50 float=left}\n\nFallback prose below image.", &mdCfg);
        ImVec2 nfMin, nfMax;
        ImGui::GetLastMarkdownImageRect(&nfMin, &nfMax);
        const auto& nfLines = ImGui::GetLastMarkdownRenderedLines();
        IMGEE_TEST_CHECK(!nfLines.empty());
        IMGEE_TEST_CHECK(nfLines.front().min.y >= nfMax.y - 0.5f);
        IMGEE_TEST_CHECK(std::fabs(nfLines.front().min.x - narrowLeftX) <= 2.0f);
        ImGui::End();

        ImGui::Render();
        CompleteHeadlessRenderTextures();
    }

    // ========================================================================
    // Wave 3 Peer-Review Polish Regression Tests:
    //  1. CalcMarkdownSize() default MarkdownConfig inheritance, caller window
    //     zoom parity, and non-leakage across passes when font_scale <= 0.0f
    //  2. Word-wrapped <center>...</center> preserving outer float=left &
    //     float=right bounds across all wrapped lines
    //  3. Tall floated image + > [!NOTE] callout non-overlap in both wide
    //     (narrows beside float) and narrow (< 220px clears below float) layouts
    //  4. Unordered & ordered list items starting immediately with a custom
    //     inline tag beside float=left
    //  5. Wrapped <style bg=...> background pill coordinates matching the
    //     wrapped text line rather than the pre-wrap cursor position
    // ========================================================================
    {
        io.DeltaTime = 1.0f / 60.0f;
        io.MousePos = ImVec2(0.0f, 0.0f);
        io.MouseDown[0] = false;
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(640.0f, 960.0f), ImGuiCond_Always);
        ImGui::Begin("Wave3PeerReviewPolishWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        StackSnapshot w3PolishSnap = StackSnapshot::Capture();

        const float polishLeftX = ImGui::GetCursorScreenPos().x;
        const float polishFullW = ImGui::GetContentRegionAvail().x;

        // 1. CalcMarkdownSize() default MarkdownConfig + zoom parity + non-leakage:
        {
            ImGui::SetDefaultMarkdownConfig(nullptr);
            const ImGuiID calcId = ImGui::GetID("##w3_polish_calc");
            const ImVec2 szNoDefBold = MD::CalcMarkdownSize(calcId, 0, "**Reset**", 0.0f, 0.0f, nullptr);

            ImGui::MarkdownConfig defBoldCfg;
            defBoldCfg.boldFont = atlasFonts.wideBold24;
            defBoldCfg.wrapWidth = 42.0f; // Ensure wrap_width == 0.0f with md_config == nullptr resets wrapWidth to 0.0f!
            ImGui::SetDefaultMarkdownConfig(&defBoldCfg);

            const ImVec2 szWithDefBold1x = MD::CalcMarkdownSize(calcId, 0, "**Reset**", 0.0f, 0.0f, nullptr);
            IMGEE_TEST_CHECK(szWithDefBold1x.x > szNoDefBold.x * 1.3f);

            // Explicit font_scale = 2.0f on pass 0 (and fresh pass 1) must scale ~2x (never 4x!) and NOT leak:
            const ImVec2 szFreshPass1_2x = MD::CalcMarkdownSize(calcId, 1, "**Reset**", 0.0f, 2.0f, nullptr);
            IMGEE_TEST_CHECK(szFreshPass1_2x.x > szWithDefBold1x.x * 1.85f);
            IMGEE_TEST_CHECK(szFreshPass1_2x.x < szWithDefBold1x.x * 2.2f);

            const ImVec2 szExplicit2x = MD::CalcMarkdownSize(calcId, 0, "**Reset**", 0.0f, 2.0f, nullptr);
            IMGEE_TEST_CHECK(szExplicit2x.x > szWithDefBold1x.x * 1.85f);
            IMGEE_TEST_CHECK(szExplicit2x.x < szWithDefBold1x.x * 2.2f);

            const ImVec2 szAfter2x = MD::CalcMarkdownSize(calcId, 0, "**Reset**", 0.0f, 0.0f, nullptr);
            IMGEE_TEST_CHECK(std::fabs(szAfter2x.x - szWithDefBold1x.x) <= 0.5f);
            IMGEE_TEST_CHECK(std::fabs(szAfter2x.y - szWithDefBold1x.y) <= 0.5f);

            // Inherit caller window's 1.5x zoom when font_scale <= 0.0f:
            ImGui::ImGeeCompat::SetWindowFontScale(1.5f);
            const ImVec2 szInherited15x = MD::CalcMarkdownSize(calcId, 0, "**Reset**", 0.0f, 0.0f, nullptr);
            ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
            IMGEE_TEST_CHECK(szInherited15x.x > szWithDefBold1x.x * 1.4f);
            IMGEE_TEST_CHECK(szInherited15x.x < szWithDefBold1x.x * 1.6f);

            ImGui::SetDefaultMarkdownConfig(nullptr);
        }

        // 2. Word-wrapped <center>...</center> beside active float=left AND float=right:
        {
            const std::string wrappedCenterFloatDoc =
                "![FL](test_logo){width=100 height=95 float=left gap=10x4}\n"
                "![FR](test_logo){width=100 height=95 float=right gap=10x4}\n"
                "<center>Long centered advisory sentence that wraps cleanly across multiple lines while staying strictly inside both left and right active float margins throughout the entire block.</center>";
            MD::TextWrapped(wrappedCenterFloatDoc, &mdCfg);

            const auto& cfLines = ImGui::GetLastMarkdownRenderedLines();
            IMGEE_TEST_CHECK(cfLines.size() >= 2);
            const float expectedMinX = polishLeftX + 100.0f + 10.0f - 2.0f;
            const float expectedMaxX = polishLeftX + polishFullW - (100.0f + 10.0f) + 2.0f;
            for (size_t li = 0; li < cfLines.size(); ++li) {
                IMGEE_TEST_CHECK(cfLines[li].min.x >= expectedMinX);
                IMGEE_TEST_CHECK(cfLines[li].max.x <= expectedMaxX);
            }
        }

        // 3a. Tall floated image + > [!NOTE] callout in a wide window (narrows cleanly beside float):
        {
            const std::string wideFloatCalloutDoc =
                "![TallFl](test_logo){width=120 height=160 float=left gap=12x4}\n\n"
                "> [!NOTE]\n"
                "> Multi-line advisory callout card beside a tall floated diagram that narrows cleanly inside the remaining column without overlapping the float.\n";
            MD::TextWrapped(wideFloatCalloutDoc, &mdCfg);

            ImVec2 tallFlMin, tallFlMax;
            ImGui::GetLastMarkdownImageRect(&tallFlMin, &tallFlMax);
            const auto& wideCalloutLines = ImGui::GetLastMarkdownRenderedLines();
            IMGEE_TEST_CHECK(wideCalloutLines.size() >= 2);
            // Confirm callout sits vertically alongside the float and horizontally strictly to its right:
            IMGEE_TEST_CHECK(wideCalloutLines.front().min.y < tallFlMax.y - 10.0f);
            for (size_t li = 0; li < wideCalloutLines.size(); ++li) {
                IMGEE_TEST_CHECK(wideCalloutLines[li].min.x >= tallFlMax.x + 12.0f + 6.0f);
                IMGEE_TEST_CHECK(wideCalloutLines[li].max.x <= polishLeftX + polishFullW + 2.0f);
            }
        }

        // 4. Unordered & ordered list items starting immediately with a custom inline tag beside float=left:
        {
            static std::vector<float> s_probeStartXs;
            s_probeStartXs.clear();
            ImGui::RegisterMarkdownTag("w3probe", [](const std::string& inner, const std::string& /*param*/) {
                s_probeStartXs.push_back(ImGui::GetCursorScreenPos().x);
                ImGui::TextUnformatted(inner.c_str());
            });

            const std::string listTagFloatDoc =
                "![ListFl](test_logo){width=100 height=70 float=left gap=12x4}\n\n"
                "* <w3probe>Tagged bullet item</w3probe>\n"
                "1. <w3probe>Tagged ordered item</w3probe>";
            MD::TextWrapped(listTagFloatDoc, &mdCfg);

            IMGEE_TEST_CHECK(s_probeStartXs.size() == 2);
            IMGEE_TEST_CHECK(s_probeStartXs[0] >= polishLeftX + 100.0f + 12.0f + 8.0f);
            IMGEE_TEST_CHECK(s_probeStartXs[1] >= polishLeftX + 100.0f + 12.0f + 8.0f);
        }

        // 5. Wrapped <style bg=...> pill background rectangle lands on the wrapped text line (not line 1):
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const int vtxBefore = dl->VtxBuffer.Size;

            ImGui::MarkdownConfig pillWrapCfg = mdCfg;
            pillWrapCfg.wrapWidth = 240.0f;
            MD::TextWrapped("Prefix words filling nearly all of line one <style color=#FFEE44 bg=#225588>HighlightedPillSpan</style>", &pillWrapCfg);

            const auto& pillLines = ImGui::GetLastMarkdownRenderedLines();
            IMGEE_TEST_CHECK(!pillLines.empty());
            const float line1BottomY = pillLines.front().max.y;

            const ImU32 expectedBgCol   = IM_COL32(0x22, 0x55, 0x88, 0xFF);
            const ImU32 expectedTextCol = IM_COL32(0xFF, 0xEE, 0x44, 0xFF);

            ImVec2 bgMin(1e9f, 1e9f), bgMax(-1e9f, -1e9f);
            ImVec2 txtMin(1e9f, 1e9f), txtMax(-1e9f, -1e9f);
            bool sawBg = false;
            bool sawTxt = false;
            for (int vi = vtxBefore; vi < dl->VtxBuffer.Size; ++vi) {
                const ImDrawVert& v = dl->VtxBuffer[vi];
                if (v.col == expectedBgCol) {
                    sawBg = true;
                    if (v.pos.x < bgMin.x) bgMin.x = v.pos.x;
                    if (v.pos.y < bgMin.y) bgMin.y = v.pos.y;
                    if (v.pos.x > bgMax.x) bgMax.x = v.pos.x;
                    if (v.pos.y > bgMax.y) bgMax.y = v.pos.y;
                } else if (v.col == expectedTextCol) {
                    sawTxt = true;
                    if (v.pos.x < txtMin.x) txtMin.x = v.pos.x;
                    if (v.pos.y < txtMin.y) txtMin.y = v.pos.y;
                    if (v.pos.x > txtMax.x) txtMax.x = v.pos.x;
                    if (v.pos.y > txtMax.y) txtMax.y = v.pos.y;
                }
            }
            IMGEE_TEST_CHECK(sawBg && sawTxt);
            // Pill background must sit on line 2 (>= line1BottomY - 2.0f) near polishLeftX, matching wrapped text:
            IMGEE_TEST_CHECK(bgMin.y >= line1BottomY - 2.0f);
            IMGEE_TEST_CHECK(std::fabs(bgMin.x - polishLeftX) <= 6.0f);
            IMGEE_TEST_CHECK(std::fabs(bgMin.y - txtMin.y) <= 5.0f);
            IMGEE_TEST_CHECK(bgMin.x <= txtMin.x + 1.0f && bgMax.x >= txtMax.x - 1.0f);
        }

        w3PolishSnap.VerifyBalanced("Wave3PeerReviewPolishWin");
        ImGui::End();

        // 3b. Tall floated image + > [!NOTE] callout in a medium-narrow window where < 220px * scale
        //     remains beside the float: callout auto-clears below the float (zero X/Y overlap):
        ImGui::SetNextWindowPos(ImVec2(680.0f, 20.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(310.0f, 420.0f), ImGuiCond_Always);
        ImGui::Begin("Wave3CalloutClearNarrowWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        const std::string narrowFloatCalloutDoc =
            "![TallNarrowFl](test_logo){width=120 height=90 float=left gap=12x4}\n\n"
            "> [!NOTE]\n"
            "> Callout clears cleanly below the float when remaining width is below 220px.\n";
        MD::TextWrapped(narrowFloatCalloutDoc, &mdCfg);

        ImVec2 narrowFlMin, narrowFlMax;
        ImGui::GetLastMarkdownImageRect(&narrowFlMin, &narrowFlMax);
        const auto& narrowCalloutLines = ImGui::GetLastMarkdownRenderedLines();
        IMGEE_TEST_CHECK(!narrowCalloutLines.empty());
        for (size_t li = 0; li < narrowCalloutLines.size(); ++li) {
            IMGEE_TEST_CHECK(narrowCalloutLines[li].min.y >= narrowFlMax.y - 0.5f);
        }
        ImGui::End();

        ImGui::Render();
        CompleteHeadlessRenderTextures();
    }

    // ========================================================================
    // Zero-Bias Vector Icon & Fallback Glyph Symmetry Regression Tests:
    //  Verifies that symmetric procedural icons (info, important, warning,
    //  caution, lightbulb, plus, cross, plane) and standalone fallback callout
    //  glyphs emit horizontally symmetric VtxBuffer extents AND per-vertex
    //  mirror geometry around center.x within < 0.05f px (catching any +0.5f
    //  ImDrawList::AddLine bias immediately, even on inner stems!).
    // ========================================================================
    {
        io.DeltaTime = 1.0f / 60.0f;
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(400.0f, 200.0f), ImGuiCond_Always);
        ImGui::Begin("ZeroBiasVectorSymmetryWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        auto verifySymmetricVertices = [&](int vStart, int vEnd, float centerX, const char* label) {
            IMGEE_TEST_CHECK(vEnd > vStart);
            float minX = 1e9f;
            float maxX = -1e9f;
            double sumDx = 0.0;
            for (int vi = vStart; vi < vEnd; ++vi) {
                const float vx = dl->VtxBuffer[vi].pos.x;
                if (vx < minX) minX = vx;
                if (vx > maxX) maxX = vx;
                sumDx += static_cast<double>(vx - centerX);
            }
            const float leftExtent = centerX - minX;
            const float rightExtent = maxX - centerX;
            const float extentAsym = std::fabs(leftExtent - rightExtent);
            const float meanDx = static_cast<float>(sumDx / static_cast<double>(vEnd - vStart));
            if (extentAsym >= 0.05f || std::fabs(meanDx) >= 0.05f) {
                std::fprintf(stderr,
                    "[FAIL] Asymmetric icon '%s': left=%.4f right=%.4f extentAsym=%.4f meanDx=%.4f\n",
                    label, leftExtent, rightExtent, extentAsym, meanDx);
            }
            IMGEE_TEST_CHECK(extentAsym < 0.05f);
            IMGEE_TEST_CHECK(std::fabs(meanDx) < 0.05f);

            // Also verify every vertex (including inner 'i' / '!' stems) has a horizontal mirror partner:
            for (int vi = vStart; vi < vEnd; ++vi) {
                const ImVec2 p = dl->VtxBuffer[vi].pos;
                const float targetX = 2.0f * centerX - p.x;
                bool foundMirror = false;
                for (int vj = vStart; vj < vEnd; ++vj) {
                    const ImVec2 q = dl->VtxBuffer[vj].pos;
                    if (std::fabs(q.x - targetX) < 0.05f && std::fabs(q.y - p.y) < 0.05f) {
                        foundMirror = true;
                        break;
                    }
                }
                if (!foundMirror) {
                    std::fprintf(stderr,
                        "[FAIL] Missing mirror vertex in '%s' for (%.4f, %.4f) around centerX=%.4f\n",
                        label, p.x, p.y, centerX);
                }
                IMGEE_TEST_CHECK(foundMirror);
            }
        };

        const char* kSymmetricIcons[] = {
            "info", "important", "warning", "caution", "lightbulb", "plus", "cross", "plane"
        };
        const float iconSz = 16.0f;
        const ImU32 iconCol = IM_COL32(240, 245, 255, 255);
        for (size_t idx = 0; idx < sizeof(kSymmetricIcons) / sizeof(kSymmetricIcons[0]); ++idx) {
            const ImVec2 iconPos(40.0f + static_cast<float>(idx) * 28.0f, 50.0f);
            const float cx = iconPos.x + iconSz * 0.5f;
            const int v0 = dl->VtxBuffer.Size;
            const bool drew = ImGui::DrawVectorIcon(dl, iconPos, iconSz, iconCol, kSymmetricIcons[idx]);
            IMGEE_TEST_CHECK(drew);
            verifySymmetricVertices(v0, dl->VtxBuffer.Size, cx, kSymmetricIcons[idx]);
        }

        // Also verify standalone fallback callout glyphs (Note, Important, Warning, Caution):
        const ImGui::Detail::CalloutKind kSymmetricFallbacks[] = {
            ImGui::Detail::CalloutKind::Note,
            ImGui::Detail::CalloutKind::Important,
            ImGui::Detail::CalloutKind::Warning,
            ImGui::Detail::CalloutKind::Caution
        };
        const char* kFallbackLabels[] = {
            "fallback:note", "fallback:important", "fallback:warning", "fallback:caution"
        };
        for (size_t idx = 0; idx < 4; ++idx) {
            const ImVec2 gPos(40.0f + static_cast<float>(idx) * 28.0f, 90.0f);
            const float cx = gPos.x + iconSz * 0.5f;
            const int v0 = dl->VtxBuffer.Size;
            ImGui::Detail::DrawMinimalCalloutGlyph(dl, gPos, iconSz, iconCol, kSymmetricFallbacks[idx]);
            verifySymmetricVertices(v0, dl->VtxBuffer.Size, cx, kFallbackLabels[idx]);
        }

        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();
    }

    // ========================================================================
    // Read-Only Indicator TimedTooltip Click-to-Toggle Regression Tests:
    //  Verifies multi-frame held-click toggle ON -> stay open across release ->
    //  dismiss on second click across ActivitySpinner, ProgressDial,
    //  CountdownDial, Badge, Kbd, and Icon (inside a movable window where
    //  Badge / Kbd trigger ActiveId == MoveId during multi-frame holds), while
    //  confirming ButtonMD("<icon undo /> <badge>OK</badge> Reset") preserves
    //  standard action-button tooltip behavior without falsely auto-toggling.
    // ========================================================================
    {
        auto setMouseInput = [&](float mx, float my, bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
            io.AddMousePosEvent(mx, my);
            io.AddMouseButtonEvent(0, down);
#else
            io.MousePos = ImVec2(mx, my);
            io.MouseDown[0] = down;
#endif
        };

        ImGui::TimedTooltip::TooltipConfig roTipCfg;
        roTipCfg.hover_delay_cycles = 60;
        roTipCfg.grace_period_cycles = 3;

        ImVec2 itemCenters[7];
        bool tipShown[7] = { false, false, false, false, false, false, false };
        bool btnMdActivated = false;

        auto renderIndicatorFrame = [&](bool captureCenters = false, ImGuiMouseCursor* outCursor = nullptr) {
            io.DeltaTime = 1.0f / 60.0f;
            ImGui::NewFrame();

            // Movable window (no ImGuiWindowFlags_NoMove) so non-ButtonBehavior items
            // (Badge / Kbd) assign ActiveId = MoveId on mouse-down!
            ImGui::SetNextWindowPos(ImVec2(25.0f, 25.0f), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(480.0f, 360.0f), ImGuiCond_Always);
            ImGui::Begin("ReadOnlyIndicatorTooltipToggleWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
            StackSnapshot roSnap = StackSnapshot::Capture();

            auto captureCenter = [&](int slot) {
                if (captureCenters) {
                    const ImVec2 mn = ImGui::GetItemRectMin();
                    const ImVec2 mx = ImGui::GetItemRectMax();
                    itemCenters[slot] = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                }
            };

            ImGui::ActivitySpinner("##ro_spin", 9.0f);
            captureCenter(0);
            tipShown[0] = ImGui::TimedTooltip::Text(&roTipCfg, "ActivitySpinner tooltip");

            ImGui::ProgressDial("##ro_prog", 0.65f, 9.0f);
            captureCenter(1);
            tipShown[1] = ImGui::TimedTooltip::TextMD(&roTipCfg, "**ProgressDial** tooltip");

            ImGui::CountdownDial("##ro_cnt", 12.0f, 30.0f, 9.0f);
            captureCenter(2);
            tipShown[2] = ImGui::TimedTooltip::Text(&roTipCfg, "CountdownDial tooltip");

            ImGui::Badge("NAV");
            captureCenter(3);
            tipShown[3] = ImGui::TimedTooltip::TextMD(&roTipCfg, "**Badge** tooltip");

            ImGui::Kbd("Ctrl+G");
            captureCenter(4);
            tipShown[4] = ImGui::TimedTooltip::Text(&roTipCfg, "Kbd shortcut tooltip");

            ImGui::Icon("info", 16.0f);
            captureCenter(5);
            tipShown[5] = ImGui::TimedTooltip::TextMD(&roTipCfg, "**Icon** tooltip");

            if (ImGui::MD::Button("<icon undo /> <badge>OK</badge> Reset")) {
                btnMdActivated = true;
            }
            captureCenter(6);
            tipShown[6] = ImGui::TimedTooltip::TextMD(&roTipCfg, "**Reset** button tooltip");

            if (outCursor) {
                *outCursor = ImGui::GetMouseCursor();
            }

            roSnap.VerifyBalanced("ReadOnlyIndicatorTooltipToggleWin");
            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        };

        // Discover item centers with mouse parked away from the window:
        setMouseInput(2.0f, 2.0f, false);
        renderIndicatorFrame(true);

        const char* kIndicatorNames[6] = {
            "ActivitySpinner", "ProgressDial", "CountdownDial", "Badge", "Kbd", "Icon"
        };
        for (int idx = 0; idx < 6; ++idx) {
            const ImVec2 c = itemCenters[idx];
            ImGuiMouseCursor cur = ImGuiMouseCursor_Arrow;

            // 1. Brief hover (< hover_delay_cycles == 60): Hand cursor shown, tooltip not yet visible
            setMouseInput(c.x, c.y, false);
            renderIndicatorFrame(false, &cur);
            renderIndicatorFrame(false, &cur);
            IMGEE_TEST_CHECK(cur == ImGuiMouseCursor_Hand);
            IMGEE_TEST_CHECK(!tipShown[idx]);

            // 2. Click and hold across 6 frames (> grace_period_cycles == 3):
            //    Must pop immediately on Frame 1 AND stay displayed across all held frames!
            for (int hf = 0; hf < 6; ++hf) {
                setMouseInput(c.x, c.y, true);
                renderIndicatorFrame();
                if (!tipShown[idx]) {
                    std::fprintf(stderr, "[FAIL] '%s' tooltip dropped on held frame %d\n", kIndicatorNames[idx], hf);
                }
                IMGEE_TEST_CHECK(tipShown[idx]);
            }

            // 3. Release mouse button and hover 2 frames: tooltip stays displayed!
            setMouseInput(c.x, c.y, false);
            renderIndicatorFrame();
            IMGEE_TEST_CHECK(tipShown[idx]);
            renderIndicatorFrame();
            IMGEE_TEST_CHECK(tipShown[idx]);

            // 4. Second multi-frame click dismisses the tooltip immediately and keeps it closed:
            setMouseInput(c.x, c.y, true);
            renderIndicatorFrame();
            IMGEE_TEST_CHECK(!tipShown[idx]);
            renderIndicatorFrame();
            IMGEE_TEST_CHECK(!tipShown[idx]);
            setMouseInput(c.x, c.y, false);
            renderIndicatorFrame();
            IMGEE_TEST_CHECK(!tipShown[idx]);
        }

        // Verify ButtonMD("<icon undo /> <badge>OK</badge> Reset") does NOT falsely auto-toggle
        // its trailing action-button tooltip on click before hover_delay_cycles:
        {
            const ImVec2 bc = itemCenters[6];
            btnMdActivated = false;
            setMouseInput(bc.x, bc.y, false);
            renderIndicatorFrame();
            renderIndicatorFrame();
            IMGEE_TEST_CHECK(!tipShown[6]);

            for (int hf = 0; hf < 4; ++hf) {
                setMouseInput(bc.x, bc.y, true);
                renderIndicatorFrame();
                IMGEE_TEST_CHECK(!tipShown[6]);
            }
            setMouseInput(bc.x, bc.y, false);
            renderIndicatorFrame();
            IMGEE_TEST_CHECK(btnMdActivated);
            IMGEE_TEST_CHECK(!tipShown[6]);
        }

        setMouseInput(2.0f, 2.0f, false);
        renderIndicatorFrame();
    }

    // ========================================================================
    // SelectPulldown Open-Button Cursor & Mouse-Wheel Consistency Tests:
    //  1. Closed + hovering opener button: Hand cursor, wheel pass-through
    //     (neither mutates *current_item nor consumes io.MouseWheel).
    //  2. Open + hovering opener button: ResizeNS cursor, wheel steps
    //     *current_item in place ("click to unlock, then scroll in place").
    //  3. Open + hovering popup list item: ResizeNS cursor, wheel steps
    //     *current_item; closing restores Hand cursor on opener button.
    // ========================================================================
    {
        auto setMouseAndWheel = [&](float mx, float my, bool down, float wheelY = 0.0f) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
            io.AddMousePosEvent(mx, my);
            io.AddMouseButtonEvent(0, down);
            if (wheelY != 0.0f) {
                io.AddMouseWheelEvent(0.0f, wheelY);
            }
#else
            io.MousePos = ImVec2(mx, my);
            io.MouseDown[0] = down;
            io.MouseWheel = wheelY;
#endif
        };

        static const char* const kModes[4] = { "Circle", "Spot", "Tower", "Chase" };
        int selectedMode = 0;
        ImVec2 btnMin(0.0f, 0.0f), btnMax(0.0f, 0.0f);
        ImGuiMouseCursor observedCursor = ImGuiMouseCursor_Arrow;
        float unconsumedWheelAfterWidget = 0.0f;
        bool stepChanged = false;

        auto renderPulldownFrame = [&](bool captureBtnRect = false) {
            io.DeltaTime = 1.0f / 60.0f;
            ImGui::NewFrame();

            ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(360.0f, 280.0f), ImGuiCond_Always);
            ImGui::Begin("SelectPulldownCursorWheelWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
            StackSnapshot pdSnap = StackSnapshot::Capture();

            const ImVec2 p0 = ImGui::GetCursorScreenPos();
            stepChanged = ImGui::SelectPulldown("##cam_mode", &selectedMode, kModes, 4, nullptr, 150.0f);
            if (captureBtnRect) {
                btnMin = p0;
                btnMax = ImVec2(p0.x + 150.0f, p0.y + ImGui::GetFrameHeight());
            }
            unconsumedWheelAfterWidget = io.MouseWheel;
            observedCursor = ImGui::GetMouseCursor();

            pdSnap.VerifyBalanced("SelectPulldownCursorWheelWin");
            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        };

        setMouseAndWheel(2.0f, 2.0f, false, 0.0f);
        renderPulldownFrame(true);
        const ImVec2 btnCenter((btnMin.x + btnMax.x) * 0.5f, (btnMin.y + btnMax.y) * 0.5f);

        // State 1: Closed + hovering opener button -> Hand cursor & wheel pass-through!
        setMouseAndWheel(btnCenter.x, btnCenter.y, false, 0.0f);
        renderPulldownFrame();
        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_Hand);

        setMouseAndWheel(btnCenter.x, btnCenter.y, false, -1.0f);
        renderPulldownFrame();
        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_Hand);
        IMGEE_TEST_CHECK(!stepChanged);
        IMGEE_TEST_CHECK(selectedMode == 0);
        IMGEE_TEST_CHECK(std::fabs(unconsumedWheelAfterWidget - (-1.0f)) < 0.01f);

        // Click + release opener button to unlock/open the pulldown without moving the mouse:
        setMouseAndWheel(btnCenter.x, btnCenter.y, true, 0.0f);
        renderPulldownFrame();
        setMouseAndWheel(btnCenter.x, btnCenter.y, false, 0.0f);
        renderPulldownFrame();

        // State 2: Open + hovering opener button -> ResizeNS cursor & wheel steps *current_item!
        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_ResizeNS);
        renderPulldownFrame();
        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_ResizeNS);

        setMouseAndWheel(btnCenter.x, btnCenter.y, false, -1.0f);
        renderPulldownFrame();
        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_ResizeNS);
        IMGEE_TEST_CHECK(stepChanged);
        IMGEE_TEST_CHECK(selectedMode == 1);
        IMGEE_TEST_CHECK(std::fabs(unconsumedWheelAfterWidget) < 0.01f);

        // State 3: Open + hovering popup item below opener button -> ResizeNS cursor & wheel steps *current_item!
        const ImVec2 popupItemPos(btnCenter.x, btnMax.y + ImGui::GetTextLineHeightWithSpacing() * 1.2f);
        setMouseAndWheel(popupItemPos.x, popupItemPos.y, false, 0.0f);
        renderPulldownFrame();
        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_ResizeNS);

        setMouseAndWheel(popupItemPos.x, popupItemPos.y, false, -1.0f);
        renderPulldownFrame();
        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_ResizeNS);
        IMGEE_TEST_CHECK(stepChanged);
        IMGEE_TEST_CHECK(selectedMode == 2);
        IMGEE_TEST_CHECK(std::fabs(unconsumedWheelAfterWidget) < 0.01f);

        // Close popup by clicking outside, then re-hover opener button -> returns to Hand cursor!
        setMouseAndWheel(320.0f, 240.0f, true, 0.0f);
        renderPulldownFrame();
        setMouseAndWheel(320.0f, 240.0f, false, 0.0f);
        renderPulldownFrame();

        setMouseAndWheel(btnCenter.x, btnCenter.y, false, 0.0f);
        renderPulldownFrame();
        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_Hand);
    }

    // =========================================================================
    // StyledText <color=#hex> Delimiter & Standalone DocumentViewer Suite
    // =========================================================================
    {
        // 1. Verify <color=#hex>...</color> and <col=#hex>...</col> parse tagName cleanly without space:
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(560.0f, 220.0f), ImGuiCond_Always);
        ImGui::Begin("StyledTextColorEqWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
        StackSnapshot stSnap = StackSnapshot::Capture();

        ImDrawList* stDl = ImGui::GetWindowDrawList();
        const int vtxBefore = stDl->VtxBuffer.Size;
        ImGui::StyledText("<color=#F5C469><b>Crosswind Advisory:</b></color> <col=#66B8FF>210@18KT</col>");
        const int vtxAfter = stDl->VtxBuffer.Size;
        IMGEE_TEST_CHECK(vtxAfter > vtxBefore);

        // Verify amber vertex color (#F5C469 -> R=0xF5, G=0xC4, B=0x69) was pushed onto rendered glyphs
        const ImU32 expectedAmber = IM_COL32(0xF5, 0xC4, 0x69, 0xFF);
        bool sawAmberGlyph = false;
        for (int vi = vtxBefore; vi < vtxAfter; ++vi) {
            if (stDl->VtxBuffer[vi].col == expectedAmber) {
                sawAmberGlyph = true;
                break;
            }
        }
        IMGEE_TEST_CHECK(sawAmberGlyph);

        stSnap.VerifyBalanced("StyledTextColorEqWin");
        ImGui::End();
        ImGui::Render();
        CompleteHeadlessRenderTextures();

        // 2. Verify ParseMarkdownToc & MakeMarkdownHeadingSlug (skipping code fences & > callouts, deduplicating slugs):
        const char* kSampleManual =
            "# Flight Deck Operations Manual\n\n"
            "Introductory overview with [Jump to Emergency](#3-emergency-procedures).\n\n"
            "```python\n"
            "# Not a heading inside backtick fence!\n"
            "## Neither is this!\n"
            "```\n\n"
            "~~~bash\n"
            "# Not a heading inside tilde fence!\n"
            "~~~\n\n"
            "> [!NOTE]\n"
            "> # Heading inside blockquote should be ignored in top-level TOC\n\n"
            "## 1. Normal Procedures ##\n\n"
            "Paragraph line 1.\n\nParagraph line 2.\n\nParagraph line 3.\n\n"
            "### Preflight Inspection\n\n"
            "Detailed preflight items.\n\n\n\n"
            "### Preflight Inspection\n\n"
            "Duplicate heading name verifying -1 slug suffix.\n\n\n\n"
            "#### Deep H4 Excluded at Default Level 3\n\n"
            "## 2. Autopilot Modes\n\n"
            "Lateral and vertical guidance modes.\n\n"
            "Paragraph A.\n\nParagraph B.\n\nParagraph C.\n\nParagraph D.\n\nParagraph E.\n\n"
            "Paragraph F.\n\nParagraph G.\n\nParagraph H.\n\nParagraph I.\n\nParagraph J.\n\n"
            "## 3. Emergency Procedures\n\n"
            "Engine fire and dual generator failure memory items.\n\n"
            "Final paragraph.\n";

        std::vector<ImGui::DocumentTocEntry> parsedToc;
        std::string firstH1;
        ImGui::ParseMarkdownToc(kSampleManual, std::strlen(kSampleManual), parsedToc, 3, &firstH1);
        IMGEE_TEST_CHECK(firstH1 == "Flight Deck Operations Manual");
        IMGEE_TEST_CHECK(parsedToc.size() == 6);
        if (parsedToc.size() == 6) {
            IMGEE_TEST_CHECK(parsedToc[0].level == 1 && parsedToc[0].slug == "flight-deck-operations-manual");
            IMGEE_TEST_CHECK(parsedToc[1].level == 2 && parsedToc[1].title == "1. Normal Procedures" && parsedToc[1].slug == "1-normal-procedures");
            IMGEE_TEST_CHECK(parsedToc[2].level == 3 && parsedToc[2].slug == "preflight-inspection");
            IMGEE_TEST_CHECK(parsedToc[3].level == 3 && parsedToc[3].slug == "preflight-inspection-1");
            IMGEE_TEST_CHECK(parsedToc[4].level == 2 && parsedToc[4].slug == "2-autopilot-modes");
            IMGEE_TEST_CHECK(parsedToc[5].level == 2 && parsedToc[5].slug == "3-emergency-procedures");
        }

        // 3. Verify ApplyDocumentViewerTheme preserves window_opacity when transparent_hud is enabled,
        //    and enforces 100% solid WindowBg.w == 1.0f & Border.w == 1.0f across all 5 presets when false:
        ImGuiStyle savedStyle = ImGui::GetStyle();
        ImGui::ApplyDocumentViewerTheme(ImGui::DocumentViewerTheme_Rusty, true, 0.72f);
        IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w - 0.72f) <= 0.005f);
        ImGui::ApplyDocumentViewerTheme(ImGui::DocumentViewerTheme_Light, true, 0.65f);
        IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w - 0.65f) <= 0.005f);
        for (int s6ThemeIdx = 0; s6ThemeIdx < ImGui::DocumentViewerTheme_COUNT; ++s6ThemeIdx) {
            ImGui::ApplyDocumentViewerTheme(s6ThemeIdx, false, 0.65f);
            IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w - 1.0f) <= 0.001f);
            IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_Border].w - 1.0f) <= 0.001f);
        }
        ImGui::GetStyle() = savedStyle;

        // 4. Multi-frame headless DocumentViewer render, zoom A/B toggle, & anchor jump verification:
        ImGui::DocumentViewerState docState;
        docState.viewport.SetZoom(1.25f);
        ImGui::DocumentViewerConfig docCfg;
        docCfg.showFitButton         = true;
        docCfg.showCursorToggle      = true;
        docCfg.showPopOutButton      = true;
        docCfg.showVrButton          = true;
        docCfg.showCloseButton       = true;
        docCfg.showReloadButton      = true;
        docCfg.showFooterCloseButton = true;

        auto renderViewerFrame = [&]() {
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(720.0f, 260.0f), ImGuiCond_Always);
            ImGui::Begin("DocViewerSmokeWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
            StackSnapshot dvSnap = StackSnapshot::Capture();

            const bool stillOpen = ImGui::DocumentViewer("##smoke_manual", kSampleManual, docState, &docCfg);
            IMGEE_TEST_CHECK(stillOpen);
            // Parent window font scale must remain strictly 1.0x after DocumentViewer returns!
            IMGEE_TEST_CHECK(std::fabs(ImGui::GetCurrentWindow()->FontWindowScale - 1.0f) <= 0.001f);

            dvSnap.VerifyBalanced("DocViewerSmokeWin");
            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        };

        renderViewerFrame();
        renderViewerFrame();
        IMGEE_TEST_CHECK(docState.toc.size() == 6);
        IMGEE_TEST_CHECK(docState.toc[5].content_y > docState.toc[1].content_y + 80.0f);

        // Verify zoom A/B reset & restore memory:
        IMGEE_TEST_CHECK(docState.viewport.ToggleResetZoom());
        IMGEE_TEST_CHECK(std::fabs(docState.viewport.zoom - 1.0f) <= 0.001f);
        IMGEE_TEST_CHECK(docState.viewport.ToggleResetZoom());
        IMGEE_TEST_CHECK(std::fabs(docState.viewport.zoom - 1.25f) <= 0.001f);

        // Verify JumpToDocumentAnchor("#3-emergency-procedures") scrolls inner viewport down to section #5:
        IMGEE_TEST_CHECK(ImGui::JumpToDocumentAnchor(docState, "#3-emergency-procedures"));
        renderViewerFrame();
        renderViewerFrame();
        IMGEE_TEST_CHECK(docState.last_scroll_y > 50.0f);
        IMGEE_TEST_CHECK(docState.active_toc_index >= 4);

        // Verify 1-click Scroll-to-Top & Return-to-Reading-Spot (ToggleDocumentScrollReset):
        const float savedReadingY = docState.last_scroll_y;
        IMGEE_TEST_CHECK(ImGui::ToggleDocumentScrollReset(docState));
        renderViewerFrame();
        renderViewerFrame();
        IMGEE_TEST_CHECK(docState.last_scroll_y <= 1.0f);
        IMGEE_TEST_CHECK(std::fabs(docState.saved_scroll_y - savedReadingY) <= 0.5f);
        IMGEE_TEST_CHECK(docState.active_toc_index == 0);

        // 1-click return to reading spot restores exact savedReadingY:
        IMGEE_TEST_CHECK(ImGui::ToggleDocumentScrollReset(docState));
        renderViewerFrame();
        renderViewerFrame();
        IMGEE_TEST_CHECK(std::fabs(docState.last_scroll_y - savedReadingY) <= 1.0f);
        IMGEE_TEST_CHECK(docState.active_toc_index >= 4);

        // Jump back to top heading (#0):
        IMGEE_TEST_CHECK(ImGui::JumpToDocumentHeading(docState, 0));
        renderViewerFrame();
        renderViewerFrame();
        IMGEE_TEST_CHECK(docState.last_scroll_y <= 5.0f);
        IMGEE_TEST_CHECK(docState.active_toc_index == 0);

        // 5. Verify HTML <img src="..." align="right|left"> float parity & <br clear="all"/> termination:
        {
            const auto htmlRight = ImGui::MarkdownImageService::ParseMarkdownImageModifiers(
                "src=\"imgee_ci_test_pixel.png\" align=\"right\" width=\"380\" alt=\"Toggle Card\"");
            IMGEE_TEST_CHECK(htmlRight.clean_url == "imgee_ci_test_pixel.png");
            IMGEE_TEST_CHECK(htmlRight.float_mode == ImGui::MarkdownImageFloat::Right);
            IMGEE_TEST_CHECK(std::fabs(htmlRight.width - 380.0f) <= 0.01f);
            IMGEE_TEST_CHECK(htmlRight.alt_text == "Toggle Card");

            const auto htmlLeft = ImGui::MarkdownImageService::ParseMarkdownImageModifiers(
                "src=\"imgee_ci_test_pixel.png\" align=\"left\" width=\"360\"");
            IMGEE_TEST_CHECK(htmlLeft.float_mode == ImGui::MarkdownImageFloat::Left);

            // Explicit nofloat / float=none overrides HTML align="right":
            const auto htmlNoFloat = ImGui::MarkdownImageService::ParseMarkdownImageModifiers(
                "src=\"imgee_ci_test_pixel.png\" align=\"right\" nofloat width=\"380\"");
            IMGEE_TEST_CHECK(htmlNoFloat.float_mode == ImGui::MarkdownImageFloat::None);
            IMGEE_TEST_CHECK(htmlNoFloat.align == ImGui::MarkdownImageAlign::Right);

            // Standard Markdown angle-bracket ![alt](<url align=right>) keeps non-floating block alignment:
            const auto mdBlockRight = ImGui::MarkdownImageService::ParseMarkdownImageModifiers(
                "<imgee_ci_test_pixel.png align=right width=200>");
            IMGEE_TEST_CHECK(mdBlockRight.float_mode == ImGui::MarkdownImageFloat::None);
            IMGEE_TEST_CHECK(mdBlockRight.align == ImGui::MarkdownImageAlign::Right);

            // Live render: <img ... align="right" .../> wraps adjacent prose and <br clear="all"/> clears past float bottom:
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(520.0f, 300.0f), ImGuiCond_Always);
            ImGui::Begin("HtmlImgFloatWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
            StackSnapshot hfSnap = StackSnapshot::Capture();

            const float startY = ImGui::GetCursorScreenPos().y;
            const std::string htmlFloatMd =
                "<img src=\"test_logo\" align=\"right\" width=\"140\" height=\"110\" alt=\"Compact Card\"/>\n\n"
                "Short wrapped text beside right-floated HTML image.\n\n"
                "<br clear=\"all\"/>";
            ImGui::MD::TextWrapped(htmlFloatMd);
            const float endY = ImGui::GetCursorScreenPos().y;
            ImVec2 imgMin(0.0f, 0.0f), imgMax(0.0f, 0.0f);
            ImGui::GetLastMarkdownImageRect(&imgMin, &imgMax);
            // Right-floated image sits near the right edge of the 520px window while <br clear="all"/> advances Y >= 110px:
            IMGEE_TEST_CHECK(imgMin.x > 300.0f);
            IMGEE_TEST_CHECK(endY >= startY + 110.0f);

            hfSnap.VerifyBalanced("HtmlImgFloatWin");
            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();
        }

        // 6. Verify Small caption height (< Regular), float-scope isolation on captions beneath floated figures,
        //    balanced wide-window Lightbox caption reading width, and Ouroboros Easter-egg vector icons:
        {
            // 6a. Ouroboros Easter-egg aliases, raw 4-byte UTF-8 glyphs, & DrawVectorIcon / MD / StyledText vertex emission:
            IMGEE_TEST_CHECK(ImGui::NormalizeIconName("\xF0\x9F\x90\x89") == "ouroboros");
            IMGEE_TEST_CHECK(ImGui::NormalizeIconName("\xF0\x9F\x90\xB2") == "ouroboros-alt");
            IMGEE_TEST_CHECK(ImGui::NormalizeIconName(":ouroboros:") == "ouroboros");
            IMGEE_TEST_CHECK(ImGui::NormalizeIconName("gee-crest") == "ouroboros");
            IMGEE_TEST_CHECK(ImGui::NormalizeIconName("dragon-alt") == "ouroboros-alt");
            IMGEE_TEST_CHECK(ImGui::IsVectorIcon("\xF0\x9F\x90\x89"));
            IMGEE_TEST_CHECK(ImGui::IsVectorIcon("\xF0\x9F\x90\xB2"));
            IMGEE_TEST_CHECK(ImGui::IsVectorIcon(":ouroboros:"));
            IMGEE_TEST_CHECK(ImGui::IsVectorIcon("ouroboros-alt"));

            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(640.0f, 420.0f), ImGuiCond_Always);
            ImGui::Begin("CaptionAndOuroborosSmokeWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
            StackSnapshot s6Snap = StackSnapshot::Capture();

            ImDrawList* s6Dl = ImGui::GetWindowDrawList();
            const int s6Vtx0 = s6Dl->VtxBuffer.Size;
            IMGEE_TEST_CHECK(ImGui::DrawVectorIcon(s6Dl, ImGui::GetCursorScreenPos(), 18.0f, IM_COL32_WHITE, "\xF0\x9F\x90\x89"));
            const int s6Vtx1 = s6Dl->VtxBuffer.Size;
            IMGEE_TEST_CHECK(s6Vtx1 > s6Vtx0);
            IMGEE_TEST_CHECK(ImGui::DrawVectorIcon(s6Dl, ImVec2(ImGui::GetCursorScreenPos().x + 24.0f, ImGui::GetCursorScreenPos().y), 18.0f, IM_COL32_WHITE, "\xF0\x9F\x90\xB2"));
            const int s6Vtx2 = s6Dl->VtxBuffer.Size;
            IMGEE_TEST_CHECK(s6Vtx2 > s6Vtx1);
            ImGui::Dummy(ImVec2(48.0f, 20.0f));

            const int s6VtxMd0 = s6Dl->VtxBuffer.Size;
            ImGui::MD::Text("\xF0\x9F\x90\x89 :ouroboros-alt: `<icon gee-crest/>`");
            IMGEE_TEST_CHECK(s6Dl->VtxBuffer.Size > s6VtxMd0);

            const int s6VtxSt0 = s6Dl->VtxBuffer.Size;
            ImGui::StyledText("Crest \xF0\x9F\x90\x89 \xF0\x9F\x90\xB2");
            IMGEE_TEST_CHECK(s6Dl->VtxBuffer.Size > s6VtxSt0);

            // 6b. Inline figure caption height (including **bold** and `code`) is strictly smaller than Regular line height:
            const float s6RegLineH = ImGui::GetTextLineHeight();
            ImGui::MD::TextWrapped("![**Fig 1:** Compact `V_MO` caption](test_logo){width=240 height=60 caption}");
            ImVec2 s6CapMin(0.0f, 0.0f), s6CapMax(0.0f, 0.0f);
            ImGui::GetLastMarkdownCaptionRect(&s6CapMin, &s6CapMax);
            const float s6CapH = s6CapMax.y - s6CapMin.y;
            IMGEE_TEST_CHECK(s6CapH > 4.0f && s6CapH < s6RegLineH - 0.25f);

            // 6c. Float-scope non-interference: active left float must NOT shift or narrow a right-floated figure's caption:
            const std::string s6DualFloatMd =
                "![Left Card](test_logo){width=160 height=120 float=left}\n\n"
                "![Right Card Multi-Word Wrapped Caption Text Under Figure](test_logo){width=160 height=70 float=right caption}\n\n"
                "<br clear=\"all\"/>";
            ImGui::MD::TextWrapped(s6DualFloatMd);
            ImVec2 s6RightImgMin(0.0f, 0.0f), s6RightImgMax(0.0f, 0.0f);
            ImVec2 s6RightCapMin(0.0f, 0.0f), s6RightCapMax(0.0f, 0.0f);
            ImGui::GetLastMarkdownImageRect(&s6RightImgMin, &s6RightImgMax);
            ImGui::GetLastMarkdownCaptionRect(&s6RightCapMin, &s6RightCapMax);
            IMGEE_TEST_CHECK(s6RightCapMin.x >= s6RightImgMin.x - 1.5f);
            IMGEE_TEST_CHECK(s6RightCapMax.x <= s6RightImgMax.x + 1.5f);

            s6Snap.VerifyBalanced("CaptionAndOuroborosSmokeWin");
            ImGui::End();
            ImGui::Render();
            CompleteHeadlessRenderTextures();

            // 6d. Balanced Lightbox caption reading measure on wide windows (clamped to ~0.68 * avail_lb_w):
            const std::string s6WideLbMd =
                "![Wide Window Lightbox](test_logo){width=120 height=80 lightbox caption=\""
                "**Balanced Reading Measure:** On wide desktop viewports, lightbox captions wrap comfortably around "
                "sixty-eight percent of the available overlay width so multi-clause technical descriptions form "
                "even, readable lines instead of stretching edge-to-edge with a two-word orphan tail.\"}";
            ImVec2 s6ThumbCenter(0.0f, 0.0f);
            auto renderWideLbFrame = [&](bool captureThumb) {
                ImGui::NewFrame();
                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(1100.0f, 480.0f), ImGuiCond_Always);
                ImGui::Begin("WideLightboxCaptionMeasureWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                ImGui::MD::TextWrapped(s6WideLbMd);
                if (captureThumb) {
                    ImVec2 mMin(0.0f, 0.0f), mMax(0.0f, 0.0f);
                    ImGui::GetLastMarkdownImageRect(&mMin, &mMax);
                    s6ThumbCenter = ImVec2((mMin.x + mMax.x) * 0.5f, (mMin.y + mMax.y) * 0.5f);
                }
                ImGui::End();
                ImGui::Render();
                CompleteHeadlessRenderTextures();
            };

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
            auto setS6Mouse = [&](float mx, float my, bool down) {
                io.AddMousePosEvent(mx, my);
                io.AddMouseButtonEvent(0, down);
            };
#else
            auto setS6Mouse = [&](float mx, float my, bool down) {
                io.MousePos = ImVec2(mx, my);
                io.MouseDown[0] = down;
            };
#endif
            setS6Mouse(5.0f, 5.0f, false);
            renderWideLbFrame(true);
            setS6Mouse(s6ThumbCenter.x, s6ThumbCenter.y, false);
            renderWideLbFrame(false);
            setS6Mouse(s6ThumbCenter.x, s6ThumbCenter.y, true);
            renderWideLbFrame(false);
            setS6Mouse(s6ThumbCenter.x, s6ThumbCenter.y, false);
            renderWideLbFrame(false);
            IMGEE_TEST_CHECK(ImGui::IsMarkdownLightboxOpen());

            ImVec2 s6PlateMin(0.0f, 0.0f), s6PlateMax(0.0f, 0.0f);
            IMGEE_TEST_CHECK(ImGui::GetActiveMarkdownLightboxCaptionPlateRect(&s6PlateMin, &s6PlateMax));
            const float s6AvailLbW = 1100.0f - 40.0f;
            const float s6TargetCapW = s6AvailLbW * 0.68f;
            const float s6PlateW = s6PlateMax.x - s6PlateMin.x;
            const float s6PlateH = s6PlateMax.y - s6PlateMin.y;
            IMGEE_TEST_CHECK(s6PlateW <= s6TargetCapW + 26.0f);
            IMGEE_TEST_CHECK(s6PlateH >= s6RegLineH * 1.45f);

            // Close via [X] close button click:
            ImVec2 s6CloseMin(0.0f, 0.0f), s6CloseMax(0.0f, 0.0f);
            ImGui::GetActiveMarkdownLightboxCloseRect(&s6CloseMin, &s6CloseMax);
            const ImVec2 s6CloseCenter((s6CloseMin.x + s6CloseMax.x) * 0.5f, (s6CloseMin.y + s6CloseMax.y) * 0.5f);
            setS6Mouse(s6CloseCenter.x, s6CloseCenter.y, true);
            renderWideLbFrame(false);
            setS6Mouse(s6CloseCenter.x, s6CloseCenter.y, false);
            renderWideLbFrame(false);
            IMGEE_TEST_CHECK(!ImGui::IsMarkdownLightboxOpen());
        }

        // 7. v1.1.0 Fix-Wave Regression Suite:
        //    (a) KnobWithReset 1-click Reset + Undo (v_last / can_restore) & is_modified-scoped reset_tooltip
        //    (b) StyledText literal unrecognized closing tags (</cam>) & inline color= auto-pop
        //    (c) TimedTooltip conditional-call frame-gap reset (>1 frame gap restarts dwell timer)
        //    (d) DocumentViewer collapsed-hyphen #slug anchor matching (-- -> -) + deferred resolution
        //    (e) Multi-line syntax-highlighted code token wrapping (DefaultRenderCodeLine)
        {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
            auto setS7Mouse = [&](float mx, float my, bool down) {
                io.AddMousePosEvent(mx, my);
                io.AddMouseButtonEvent(0, down);
            };
#else
            auto setS7Mouse = [&](float mx, float my, bool down) {
                io.MousePos = ImVec2(mx, my);
                io.MouseDown[0] = down;
            };
#endif

            // 7a. KnobWithReset 1-click Reset-with-Undo (v_last) + custom reset_tooltip scoped to is_modified:
            {
                float knobVal = 0.35f;
                const float knobDef = 0.80f;
                float knobLast = knobDef;
                ImVec2 resetBtnCenter(0.0f, 0.0f);
                ImGui::TimedTooltip::TooltipConfig s7TipCfg = ImGui::TimedTooltip::GetConfig();
                s7TipCfg.hover_delay_cycles = 6;
                s7TipCfg.grace_period_cycles = 0;
                s7TipCfg.dismiss_cooldown_sec = 0.0f;
                ImGui::TimedTooltip::SetDefaultTooltipConfig(&s7TipCfg);

                ImGuiID capturedTipId = 0;
                auto drawKnobFrame = [&](bool measureResetCenter) {
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(420.0f, 180.0f), ImGuiCond_Always);
                    ImGui::Begin("KnobResetUndoRegWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot kSnap = StackSnapshot::Capture();
                    const ImVec2 kStart = ImGui::GetCursorScreenPos();
                    const float frameH = ImGui::GetFrameHeight();
                    const float kRad = ImMax(8.0f, frameH * 0.75f);
                    const float kDiam = kRad * 2.0f;
                    const float innerSp = ImGui::GetStyle().ItemInnerSpacing.x;
                    (void)ImGui::KnobWithReset(
                        "Gain##s7_knob", &knobVal, knobDef, 0.0f, 1.0f, "%.0f%%",
                        0.0f, 0.01f, "Custom reset gain!", ImGuiKnobFlags_NoValueText, &knobLast);
                    if (measureResetCenter) {
                        resetBtnCenter = ImVec2(kStart.x + kDiam + innerSp + frameH * 0.5f,
                                                kStart.y + kDiam * 0.5f);
                    }
                    capturedTipId = ImGui::TimedTooltip::GetActiveTooltipID();
                    kSnap.VerifyBalanced("KnobResetUndoRegWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                };

                // Measure reset button position while modified (0.35 != 0.80):
                setS7Mouse(2.0f, 2.0f, false);
                drawKnobFrame(true);

                // Hover reset button while modified -> custom reset_tooltip activates:
                setS7Mouse(resetBtnCenter.x, resetBtnCenter.y, false);
                for (int hf = 0; hf < 7; ++hf) drawKnobFrame(false);
                const ImGuiID modTipId = capturedTipId;
                IMGEE_TEST_CHECK(modTipId != 0);
                const ImGuiID modTextHash = ImGui::TimedTooltip::GetTooltipStateMap()[modTipId].last_text_hash;

                // Click 1: Reset modified 0.35f -> default 0.80f (saves 0.35f into knobLast):
                setS7Mouse(resetBtnCenter.x, resetBtnCenter.y, true);
                drawKnobFrame(false);
                setS7Mouse(resetBtnCenter.x, resetBtnCenter.y, false);
                drawKnobFrame(false);
                IMGEE_TEST_CHECK(std::fabs(knobVal - knobDef) < 0.001f);
                IMGEE_TEST_CHECK(std::fabs(knobLast - 0.35f) < 0.001f);

                // Hover reset button while at default with undo available -> tooltip MUST switch off custom reset_tooltip:
                setS7Mouse(2.0f, 2.0f, false);
                drawKnobFrame(false);
                drawKnobFrame(false);
                setS7Mouse(resetBtnCenter.x, resetBtnCenter.y, false);
                for (int hf = 0; hf < 7; ++hf) drawKnobFrame(false);
                const ImGuiID undoTipId = capturedTipId;
                IMGEE_TEST_CHECK(undoTipId != 0);
                const ImGuiID undoTextHash = ImGui::TimedTooltip::GetTooltipStateMap()[undoTipId].last_text_hash;
                IMGEE_TEST_CHECK(undoTextHash != modTextHash);

                // Click 2: 1-click Undo restores previous 0.35f from knobLast:
                setS7Mouse(resetBtnCenter.x, resetBtnCenter.y, true);
                drawKnobFrame(false);
                setS7Mouse(resetBtnCenter.x, resetBtnCenter.y, false);
                drawKnobFrame(false);
                IMGEE_TEST_CHECK(std::fabs(knobVal - 0.35f) < 0.001f);

                ImGui::TimedTooltip::SetDefaultTooltipConfig(nullptr);
                ImGui::TimedTooltip::ClearActiveTooltip();
                setS7Mouse(2.0f, 2.0f, false);
            }

            // 7b. StyledText unrecognized closing tags (</cam>) rendered literally + inline color= auto-pop:
            {
                ImGui::NewFrame();
                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(520.0f, 220.0f), ImGuiCond_Always);
                ImGui::Begin("StyledTextRegWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                StackSnapshot s7StSnap = StackSnapshot::Capture();
                ImDrawList* s7StDl = ImGui::GetWindowDrawList();

                const int vBase0 = s7StDl->VtxBuffer.Size;
                ImGui::StyledText("Prefix  Suffix");
                const int vBaseDelta = s7StDl->VtxBuffer.Size - vBase0;

                const int vTag0 = s7StDl->VtxBuffer.Size;
                ImGui::StyledText("Prefix </cam> Suffix");
                const int vTagDelta = s7StDl->VtxBuffer.Size - vTag0;
                IMGEE_TEST_CHECK(vTagDelta > vBaseDelta);

                // Inline color= attribute on opening formatting tags must auto-pop on closing tag without leaking color stack:
                ImGui::StyledText("<b color=#ff8800>Bold Orange</b> <mono color=#40c0ff>Mono Cyan</mono> <i color=green>Italic Green</i>");

                s7StSnap.VerifyBalanced("StyledTextRegWin");
                ImGui::End();
                ImGui::Render();
                CompleteHeadlessRenderTextures();
            }

            // 7c. TimedTooltip conditional-call frame-gap reset (>1 frame gap restarts dwell timer):
            {
                ImGui::TimedTooltip::TooltipConfig gapCfg = ImGui::TimedTooltip::GetConfig();
                gapCfg.hover_delay_cycles = 6;
                ImGui::TimedTooltip::ClearActiveTooltip();
                ImGuiID condTipId = 0;

                auto runCondFrame = [&](bool callTip, bool& outShown) {
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(320.0f, 120.0f), ImGuiCond_Always);
                    ImGui::Begin("CondTipGapWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    condTipId = ImGui::GetID("##s7_cond_tip");
                    outShown = false;
                    if (callTip) {
                        outShown = ImGui::TimedTooltip::TextProxy(condTipId, true, &gapCfg, "Conditional frame-gap tip");
                    }
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                };

                bool shown = false;
                setS7Mouse(60.0f, 60.0f, false);
                // Hover for 5 frames (just under hover_delay_cycles = 6):
                for (int f = 0; f < 5; ++f) {
                    runCondFrame(true, shown);
                    IMGEE_TEST_CHECK(!shown);
                }
                // Skip calling TextProxy for 2 frames (frame gap > 1):
                runCondFrame(false, shown);
                runCondFrame(false, shown);

                // Re-entering on frame 1..5 MUST NOT instant-pop (timer reset by frame gap!):
                for (int f = 0; f < 5; ++f) {
                    runCondFrame(true, shown);
                    IMGEE_TEST_CHECK(!shown);
                }
                // Frame 6 of continuous hover shows cleanly:
                runCondFrame(true, shown);
                IMGEE_TEST_CHECK(shown);
                ImGui::TimedTooltip::ClearActiveTooltip();
                setS7Mouse(2.0f, 2.0f, false);
            }

            // 7d. DocumentViewer collapsed-hyphen #slug anchor matching (-- -> -) + deferred resolution:
            {
                std::string hyphenDoc = "# 1. Overview\n\n";
                for (int p = 0; p < 12; ++p) hyphenDoc += "Overview filler paragraph line for scrollable document height.\n\n";
                hyphenDoc += "## 2. Climb & Cruise\n\n";
                for (int p = 0; p < 12; ++p) hyphenDoc += "Climb and cruise performance filler paragraph line.\n\n";
                hyphenDoc += "## 3. Missed Approach -- Holding\n\n";
                for (int p = 0; p < 12; ++p) hyphenDoc += "Holding pattern notes and missed approach procedure details.\n\n";

                ImGui::DocumentViewerState dvHyphenState;
                ImGui::DocumentViewerConfig dvHyphenCfg;
                dvHyphenCfg.title = "Slug Test";

                // Deferred single-hyphen jump before TOC is even parsed:
                IMGEE_TEST_CHECK(ImGui::JumpToDocumentAnchor(dvHyphenState, "#3-missed-approach-holding"));
                for (int f = 0; f < 2; ++f) {
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(640.0f, 260.0f), ImGuiCond_Always);
                    ImGui::Begin("DocViewerSlugRegWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                    StackSnapshot dvSnap = StackSnapshot::Capture();
                    (void)ImGui::DocumentViewer("##s7_slug_dv", hyphenDoc, dvHyphenState, &dvHyphenCfg);
                    dvSnap.VerifyBalanced("DocViewerSlugRegWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }

                IMGEE_TEST_CHECK(dvHyphenState.toc.size() == 3);
                IMGEE_TEST_CHECK(dvHyphenState.toc[1].slug == "2-climb--cruise");
                IMGEE_TEST_CHECK(dvHyphenState.toc[2].slug == "3-missed-approach----holding");
                IMGEE_TEST_CHECK(dvHyphenState.last_scroll_y > 100.0f);
                IMGEE_TEST_CHECK(dvHyphenState.active_toc_index == 2);

                // Immediate single-hyphen jump after TOC is populated:
                IMGEE_TEST_CHECK(ImGui::JumpToDocumentAnchor(dvHyphenState, "#2-climb-cruise"));
                IMGEE_TEST_CHECK(dvHyphenState.active_toc_index == 1);
                IMGEE_TEST_CHECK(dvHyphenState.pending_scroll_toc_index == 1);
            }

            // 7e. Multi-line syntax-highlighted code token wrapping (DefaultRenderCodeLine):
            {
                const std::string longCodeMd =
                    "```cpp\n"
                    "const char* kLongLiteral = \"This is a deliberately very long C++ string token that must wrap cleanly across multiple visual lines inside a narrow viewport\"; int trailingToken = 42; // and a long trailing comment explaining multi-line syntax highlighting wrap continuity\n"
                    "```\n";
                ImGui::NewFrame();
                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(240.0f, 360.0f), ImGuiCond_Always);
                ImGui::Begin("CodeWrapRegWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                StackSnapshot cwSnap = StackSnapshot::Capture();
                const float yBefore = ImGui::GetCursorScreenPos().y;
                const float lineH = ImGui::GetTextLineHeight();
                ImGui::MD::TextWrapped(longCodeMd);
                const float yAfter = ImGui::GetCursorScreenPos().y;
                IMGEE_TEST_CHECK((yAfter - yBefore) > lineH * 4.0f);
                cwSnap.VerifyBalanced("CodeWrapRegWin");
                ImGui::End();
                ImGui::Render();
                CompleteHeadlessRenderTextures();
            }

            // 7f. ImGee v1.2.0 In-Document Live Search ("Find in Doc") Regression Suite:
            {
                std::string s8Doc =
                    "# Beacon Overview\n\n"
                    "Plain prose mentioning a beacon once, plus a [beacon link](#beacon-overview).\n\n"
                    "Inline styled tags: <color=cyan>Beacon</color> and <badge=info>beacon</badge> and <pill=green>Beacon</pill>.\n\n"
                    "| System | Note |\n"
                    "| :--- | :--- |\n"
                    "| Nav | Active beacon status |\n\n"
                    "```cpp\n"
                    "int beaconCount = 3; // trailing beacon comment\n"
                    "```\n\n";
                for (int s8p = 0; s8p < 22; ++s8p) {
                    s8Doc += "Filler paragraph line to push the final match far below the fold in the scrollable viewport.\n\n";
                }
                s8Doc += "## Bottom Section\n\nFinal bottom beacon marker for auto-scroll verification.\n";

                ImGui::DocumentViewerState s8State;
                ImGui::DocumentViewerConfig s8Cfg;
                s8Cfg.title = "Find In Doc Test";
                IMGEE_TEST_CHECK(s8Cfg.showSearchButton == true);
                IMGEE_TEST_CHECK(s8Cfg.enableSearchShortcut == false);
                IMGEE_TEST_CHECK(s8State.search_open == false);

                auto runS8Frame = [&](int themeIdx = ImGui::DocumentViewerTheme_Charcoal) {
                    s8State.theme_index = themeIdx;
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(640.0f, 280.0f), ImGuiCond_Always);
                    ImGui::Begin("DocViewerFindRegWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                    StackSnapshot s8Snap = StackSnapshot::Capture();
                    (void)ImGui::DocumentViewer("##s8_find_dv", s8Doc, s8State, &s8Cfg);
                    s8Snap.VerifyBalanced("DocViewerFindRegWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                };

                // 1. Open search, type case-insensitive query "Beacon"
                ImGui::OpenDocumentSearch(s8State);
                IMGEE_TEST_CHECK(s8State.search_open == true);
                IMGEE_TEST_CHECK(s8State.search_focus_requested == true);
                std::snprintf(s8State.search_query, sizeof(s8State.search_query), "%s", "Beacon");
                runS8Frame();

                // Matches expected (case-insensitive):
                // 1: Heading "Beacon Overview"
                // 2: Prose "beacon once"
                // 3: Link "beacon link"
                // 4: <color=cyan>Beacon</color>
                // 5: <badge=info>beacon</badge>
                // 6: <pill=green>Beacon</pill>
                // 7: Table cell "Active beacon status"
                // 8: Code token "beaconCount"
                // 9: Code comment "trailing beacon comment"
                // 10: Bottom section "Final bottom beacon marker"
                IMGEE_TEST_CHECK(s8State.search_match_count == 10);
                IMGEE_TEST_CHECK(s8State.search_match_ys.size() == 10u);
                IMGEE_TEST_CHECK(s8State.search_active_index == 0);
                IMGEE_TEST_CHECK(s8State.search_match_ys.back() > s8State.search_match_ys.front() + 250.0f);

                // 2. Case-sensitive toggle ("Beacon" with capital B appears 3 times: Heading, <color>, <pill>)
                s8State.search_case_sensitive = true;
                runS8Frame(ImGui::DocumentViewerTheme_Light); // Exercise Paper Light highlight palette too
                IMGEE_TEST_CHECK(s8State.search_match_count == 3);
                IMGEE_TEST_CHECK(s8State.search_active_index == 0);

                // 3. Switch back to case-insensitive, test circular Prev/Next stepping & auto-scroll
                s8State.search_case_sensitive = false;
                runS8Frame();
                IMGEE_TEST_CHECK(s8State.search_match_count == 10);

                // Step backward from 0 -> wraps circularly to 9 (the far-bottom match!)
                IMGEE_TEST_CHECK(ImGui::StepDocumentSearchMatch(s8State, -1));
                IMGEE_TEST_CHECK(s8State.search_active_index == 9);
                IMGEE_TEST_CHECK(s8State.search_pending_scroll == true);
                runS8Frame(); // Issues SetScrollY to match 9
                runS8Frame(); // Applies ScrollTarget.y and updates last_scroll_y
                IMGEE_TEST_CHECK(s8State.last_scroll_y > 150.0f);

                // Step forward from 9 -> wraps circularly back to 0 (top of doc)
                IMGEE_TEST_CHECK(ImGui::StepDocumentSearchMatch(s8State, +1));
                IMGEE_TEST_CHECK(s8State.search_active_index == 0);
                runS8Frame();
                runS8Frame();
                IMGEE_TEST_CHECK(s8State.last_scroll_y < 40.0f);

                // Zoom to 1.5x and step to bottom match again (verify zoom-invariant auto-scroll)
                s8State.viewport.SetZoom(1.5f);
                IMGEE_TEST_CHECK(ImGui::StepDocumentSearchMatch(s8State, -1));
                runS8Frame();
                runS8Frame();
                IMGEE_TEST_CHECK(s8State.last_scroll_y > 200.0f);

                // 4. Closing [X] preserves search_query while clearing highlights/match_count
                ImGui::CloseDocumentSearch(s8State);
                IMGEE_TEST_CHECK(s8State.search_open == false);
                IMGEE_TEST_CHECK(s8State.search_match_count == 0);
                IMGEE_TEST_CHECK(s8State.search_match_ys.empty());
                IMGEE_TEST_CHECK(std::string(s8State.search_query) == "Beacon");
                runS8Frame();
                IMGEE_TEST_CHECK(s8State.search_match_count == 0);

                // Reopening preserves query and requests focus + scroll
                ImGui::OpenDocumentSearch(s8State);
                IMGEE_TEST_CHECK(s8State.search_open == true);
                IMGEE_TEST_CHECK(s8State.search_focus_requested == true);
                IMGEE_TEST_CHECK(s8State.search_pending_scroll == true);
                IMGEE_TEST_CHECK(std::string(s8State.search_query) == "Beacon");

                // 5. Verify direct StyledTextUnformatted honors ScopedMarkdownSearchContext AND emits highlight BEHIND text
                {
                    std::vector<float> s8StyledYs;
                    ImGui::MarkdownDetail::MarkdownSearchContext s8StyledCtx;
                    s8StyledCtx.query         = "Altimeter";
                    s8StyledCtx.queryLen      = 9u;
                    s8StyledCtx.caseSensitive = false;
                    s8StyledCtx.activeIndex   = 0;
                    s8StyledCtx.matchLocalYs  = &s8StyledYs;

                    int vtxBeforeNoSearch = 0, vtxAfterNoSearch = 0;
                    int vtxBeforeSearch   = 0, vtxAfterSearch   = 0;
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(480.0f, 160.0f), ImGuiCond_Always);
                    ImGui::Begin("StyledSearchOrderWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    ImDrawList* s8Dl = ImGui::GetWindowDrawList();

                    vtxBeforeNoSearch = s8Dl->VtxBuffer.Size;
                    ImGui::StyledTextUnformatted("Check <b>Altimeter</b> and <color=cyan>altimeter</color> setting.");
                    vtxAfterNoSearch = s8Dl->VtxBuffer.Size;

                    vtxBeforeSearch = s8Dl->VtxBuffer.Size;
                    {
                        ImGui::MarkdownDetail::ScopedMarkdownSearchContext s8Scope(&s8StyledCtx);
                        ImGui::StyledTextUnformatted("Check <b>Altimeter</b> and <color=cyan>altimeter</color> setting.");
                    }
                    vtxAfterSearch = s8Dl->VtxBuffer.Size;

                    IMGEE_TEST_CHECK(s8StyledCtx.matchCount == 2);
                    IMGEE_TEST_CHECK(s8StyledYs.size() == 2u);
                    // Highlight fill + active border must emit extra vertices compared to unhighlighted StyledText!
                    IMGEE_TEST_CHECK((vtxAfterSearch - vtxBeforeSearch) > (vtxAfterNoSearch - vtxBeforeNoSearch));
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }
            }

            // 7g. Respect custom '>' emphasis delimiter in PreprocessMarkdownBlockquotesAndAlerts:
            {
                ImGui::MarkdownConfig s9Cfg;
                s9Cfg.emphasisChars = "*_$><`~^";

                const std::string s9OnlyEmph = ">>Important:>> _not_ ok `.acf`\n>> >> marker\n>tight\n";
                std::string s9OnlyOut;
                IMGEE_TEST_CHECK(!ImGui::PreprocessMarkdownBlockquotesAndAlerts(
                    s9OnlyEmph.c_str(), s9OnlyEmph.size(), s9OnlyOut, &s9Cfg));

                const std::string s9MixedDoc =
                    ">>Important:>> _not_ ok `.acf`\n"
                    ">> >> marker line\n\n"
                    "> [!NOTE]\n"
                    "> Callout body stays intact\n\n"
                    "> Standard spaced blockquote\n"
                    ">\n"
                    "> > Nested spaced blockquote\n";
                std::string s9MixedOut;
                IMGEE_TEST_CHECK(ImGui::PreprocessMarkdownBlockquotesAndAlerts(
                    s9MixedDoc.c_str(), s9MixedDoc.size(), s9MixedOut, &s9Cfg));
                IMGEE_TEST_CHECK(s9MixedOut.find(">>Important:>> _not_ ok `.acf`\n") != std::string::npos);
                IMGEE_TEST_CHECK(s9MixedOut.find(">> >> marker line\n") != std::string::npos);
                IMGEE_TEST_CHECK(s9MixedOut.find("<blockquote>\n>Important") == std::string::npos);
                IMGEE_TEST_CHECK(s9MixedOut.find("<callout type=note>\nCallout body stays intact\n</callout>") != std::string::npos);
                IMGEE_TEST_CHECK(s9MixedOut.find("<blockquote>\nStandard spaced blockquote\n\n> Nested spaced blockquote\n</blockquote>") != std::string::npos);

                // Default config (without '>' in emphasisChars) still treats tight ">text" as blockquote
                const std::string s9Tight = ">tight quote\n";
                std::string s9TightOut;
                IMGEE_TEST_CHECK(ImGui::PreprocessMarkdownBlockquotesAndAlerts(
                    s9Tight.c_str(), s9Tight.size(), s9TightOut));
                IMGEE_TEST_CHECK(s9TightOut.find("<blockquote>\ntight quote\n</blockquote>") != std::string::npos);

                // Live MarkdownExt render pass with custom '>' emphasisChars verifies stack integrity
                ImGui::NewFrame();
                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(520.0f, 260.0f), ImGuiCond_Always);
                ImGui::Begin("CustomGtEmphWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                StackSnapshot s9Snap = StackSnapshot::Capture();
                ImGui::MarkdownExt(s9MixedDoc, &s9Cfg);
                s9Snap.VerifyBalanced("CustomGtEmphWin");
                ImGui::End();
                ImGui::Render();
                CompleteHeadlessRenderTextures();
            }

            // 7h. ImGee v1.2.1 Typographic Word-Wrap Regression Suite:
            //     Prevent stranded leading '.' (e.g. "an ." / "acf-based") and orphaned leading
            //     closing/trailing punctuation (e.g. "(i.e." / ", third-party"), while keeping
            //     ultra-long spaceless tokens wrapping forward without stalling.
            {
                const std::string s10AcfCodeMd  = "assuming target is an `.acf`-based aircraft";
                const std::string s10AcfPlainMd = "assuming target is an .acf-based aircraft";
                const std::string s10ObjCodeMd  = "custom scenery in `.obj`-based aircraft";
                const std::string s10IeMd       = "views in X-Plane (i.e., third-party models)";
                const std::string s10LongMd     = "https://example.com/ultra_long_spaceless_token_with.dots,commas;and:colons/end";

                auto findFirstMatchY = [](const std::string& md, const ImGui::MarkdownConfig& cfg, const char* needle, size_t& outLineCount) -> float {
                    std::vector<float> ys;
                    ImGui::MarkdownDetail::MarkdownSearchContext sc;
                    sc.query         = needle;
                    sc.queryLen      = std::strlen(needle);
                    sc.caseSensitive = true;
                    sc.activeIndex   = 0;
                    sc.matchLocalYs  = &ys;
                    {
                        ImGui::MarkdownDetail::ScopedMarkdownSearchContext scope(&sc);
                        ImGui::MarkdownExt(md, &cfg);
                    }
                    outLineCount = ImGui::GetLastMarkdownRenderedLines().size();
                    IMGEE_TEST_CHECK(!ys.empty());
                    return ys.front();
                };

                bool sawMultiLineAcfCode  = false;
                bool sawMultiLineAcfPlain = false;
                bool sawMultiLineObjCode  = false;
                bool sawMultiLineIe       = false;

                // Sweep narrow-to-medium widths (step 3px) across every real-world wrap trap
                for (int s10W = 90; s10W <= 310; s10W += 3) {
                    ImGui::MarkdownConfig s10Cfg;
                    s10Cfg.wrapWidth = static_cast<float>(s10W);

                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(480.0f, 520.0f), ImGuiCond_Always);
                    ImGui::Begin("TypoWrapRegWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot s10Snap = StackSnapshot::Capture();

                    // 1. Backtick code span "`.acf`": '.' and "acf" must stay on the exact same line
                    {
                        size_t linesA = 0, linesB = 0;
                        const float yStart = ImGui::GetCursorScreenPos().y;
                        const float dotY = findFirstMatchY(s10AcfCodeMd, s10Cfg, ".", linesA);
                        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, yStart));
                        const float acfY = findFirstMatchY(s10AcfCodeMd, s10Cfg, "acf", linesB);
                        IMGEE_TEST_CHECK(std::fabs(dotY - acfY) < 1.5f);
                        if (linesA >= 2u) sawMultiLineAcfCode = true;
                    }

                    // 2. Plain text ".acf-based": '.' and "acf" must stay on the exact same line
                    {
                        size_t linesA = 0, linesB = 0;
                        const float yStart = ImGui::GetCursorScreenPos().y;
                        const float dotY = findFirstMatchY(s10AcfPlainMd, s10Cfg, ".", linesA);
                        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, yStart));
                        const float acfY = findFirstMatchY(s10AcfPlainMd, s10Cfg, "acf", linesB);
                        IMGEE_TEST_CHECK(std::fabs(dotY - acfY) < 1.5f);
                        if (linesA >= 2u) sawMultiLineAcfPlain = true;
                    }

                    // 3. Backtick code span "`.obj`": '.' and "obj" must stay on the exact same line
                    {
                        size_t linesA = 0, linesB = 0;
                        const float yStart = ImGui::GetCursorScreenPos().y;
                        const float dotY = findFirstMatchY(s10ObjCodeMd, s10Cfg, ".", linesA);
                        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, yStart));
                        const float objY = findFirstMatchY(s10ObjCodeMd, s10Cfg, "obj", linesB);
                        IMGEE_TEST_CHECK(std::fabs(dotY - objY) < 1.5f);
                        if (linesA >= 2u) sawMultiLineObjCode = true;
                    }

                    // 4. "(i.e.,": "(i.e." and "," must stay on the exact same line (no orphaned leading comma!)
                    {
                        size_t linesA = 0, linesB = 0;
                        const float yStart = ImGui::GetCursorScreenPos().y;
                        const float ieY = findFirstMatchY(s10IeMd, s10Cfg, "(i.e.", linesA);
                        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, yStart));
                        const float commaY = findFirstMatchY(s10IeMd, s10Cfg, ",", linesB);
                        IMGEE_TEST_CHECK(std::fabs(ieY - commaY) < 1.5f);
                        if (linesA >= 2u) sawMultiLineIe = true;
                    }

                    // 5. Ultra-long spaceless token must wrap cleanly across multiple lines without stalling
                    if (s10W == 120) {
                        ImGui::MarkdownExt(s10LongMd, &s10Cfg);
                        const auto& longLines = ImGui::GetLastMarkdownRenderedLines();
                        IMGEE_TEST_CHECK(longLines.size() >= 2u);
                        IMGEE_TEST_CHECK(longLines.back().min.y > longLines.front().min.y + 4.0f);
                    }

                    s10Snap.VerifyBalanced("TypoWrapRegWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }

                IMGEE_TEST_CHECK(sawMultiLineAcfCode);
                IMGEE_TEST_CHECK(sawMultiLineAcfPlain);
                IMGEE_TEST_CHECK(sawMultiLineObjCode);
                IMGEE_TEST_CHECK(sawMultiLineIe);
            }

            // 7i. ImGee v1.3.0 Hover-Latching Menu Strip Regression Suite:
            //     Click-to-latch, forward/backward hover-glide, direct sibling click (no swallow
            //     or release bounce), muscle-memory toggle close, click-outside unlatch, disabled
            //     trigger guard, multi-ImGuiContext isolation, and recycled context frame reset.
            {
                auto setS11Mouse = [&](ImGuiIO& targetIo, float x, float y, bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                    targetIo.AddMousePosEvent(x, y);
                    targetIo.AddMouseButtonEvent(0, down);
#else
                    targetIo.MousePos = ImVec2(x, y);
                    targetIo.MouseDown[0] = down;
#endif
                };

                ImGui::MenuStripConfig s11Cfg;
                s11Cfg.anchor = ImGuiPopupAnchor_BelowItem;
                s11Cfg.align  = ImGuiPopupAlign_Left;
                IMGEE_TEST_CHECK(s11Cfg.showCaret == true);

                ImVec2 s11CenterA(0.0f, 0.0f);
                ImVec2 s11CenterB(0.0f, 0.0f);
                ImVec2 s11CenterC(0.0f, 0.0f);
                bool s11OpenA = false, s11OpenB = false, s11OpenC = false;
                bool s11StripOpenQuery = false;
                ImVec2 s11StripPopSize(0.0f, 0.0f);

                auto runS11Frame = [&](float mx, float my, bool down, bool lightTheme = false) {
                    setS11Mouse(io, mx, my, down);
                    ImGui::NewFrame();
                    if (lightTheme) {
                        ImGui::StyleColorsLight();
                    } else {
                        ImGui::StyleColorsDark();
                    }
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(520.0f, 300.0f), ImGuiCond_Always);
                    ImGui::Begin("MenuStripRegWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar);
                    StackSnapshot s11Snap = StackSnapshot::Capture();
                    s11OpenA = s11OpenB = s11OpenC = false;

                    if (ImGui::BeginMenuStrip("##s11_strip", &s11Cfg)) {
                        if (ImGui::BeginStripMenu("View", "**View Modes**", true, 84.0f)) {
                            s11OpenA = true;
                            ImGui::MenuItem("Cockpit");
                            ImGui::MenuItem("Chase");
                            ImGui::EndStripMenu();
                        }
                        if (s11CenterA.x == 0.0f) {
                            ImVec2 rMin = ImGui::GetItemRectMin();
                            ImVec2 rMax = ImGui::GetItemRectMax();
                            s11CenterA = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                        }

                        if (ImGui::BeginStripMenu("Track", "**Tracking**", true, 84.0f, ImGuiPopupAnchor_BelowItem, ImGuiPopupAlign_Left)) {
                            s11OpenB = true;
                            ImGui::MenuItem("User Aircraft");
                            ImGui::MenuItem("Nearest AI");
                            ImGui::EndStripMenu();
                        }
                        if (s11CenterB.x == 0.0f) {
                            ImVec2 rMin = ImGui::GetItemRectMin();
                            ImVec2 rMax = ImGui::GetItemRectMax();
                            s11CenterB = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                        }

                        if (ImGui::BeginStripMenu("Locked", "**Disabled Menu**", false, 84.0f)) {
                            s11OpenC = true;
                            ImGui::MenuItem("Unreachable");
                            ImGui::EndStripMenu();
                        }
                        if (s11CenterC.x == 0.0f) {
                            ImVec2 rMin = ImGui::GetItemRectMin();
                            ImVec2 rMax = ImGui::GetItemRectMax();
                            s11CenterC = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                        }

                        ImGui::EndMenuStrip();
                    }

                    s11StripOpenQuery = ImGui::IsMenuStripOpen("##s11_strip");
                    s11StripPopSize   = ImGui::GetMenuStripLastPopupSize("##s11_strip");
                    s11Snap.VerifyBalanced("MenuStripRegWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                };

                // 1. Warm-up layout pass to measure trigger centers
                runS11Frame(5.0f, 5.0f, false);
                IMGEE_TEST_CHECK(!s11OpenA && !s11OpenB && !s11StripOpenQuery);
                IMGEE_TEST_CHECK(s11CenterB.x > s11CenterA.x + 50.0f);
                IMGEE_TEST_CHECK(s11CenterC.x > s11CenterB.x + 50.0f);

                // 2. Hover then click Trigger A -> opens & latches strip (and exercise Paper Light active ring)
                runS11Frame(s11CenterA.x, s11CenterA.y, false, true);
                runS11Frame(s11CenterA.x, s11CenterA.y, true, true);
                runS11Frame(s11CenterA.x, s11CenterA.y, false, true);
                IMGEE_TEST_CHECK(s11OpenA && !s11OpenB && s11StripOpenQuery);
                IMGEE_TEST_CHECK(s11StripPopSize.y > 10.0f);

                // 3. Forward hover-glide onto Trigger B (no click!) -> switches to B on same frame
                runS11Frame(s11CenterB.x, s11CenterB.y, false);
                IMGEE_TEST_CHECK(!s11OpenA && s11OpenB && s11StripOpenQuery);

                // 4. Hovering disabled Trigger C must NOT switch away from B or open C
                runS11Frame(s11CenterC.x, s11CenterC.y, false);
                IMGEE_TEST_CHECK(!s11OpenC && s11OpenB && s11StripOpenQuery);

                // 5. Backward hover-glide back to Trigger A (no click!) -> switches to A on same frame
                runS11Frame(s11CenterA.x, s11CenterA.y, false);
                IMGEE_TEST_CHECK(s11OpenA && !s11OpenB && s11StripOpenQuery);

                // 6. Direct sibling click: while A is open, click directly on B (down + release) -> B opens & STAYS open!
                runS11Frame(s11CenterB.x, s11CenterB.y, true);
                IMGEE_TEST_CHECK(!s11OpenA && s11OpenB && s11StripOpenQuery);
                runS11Frame(s11CenterB.x, s11CenterB.y, false);
                IMGEE_TEST_CHECK(!s11OpenA && s11OpenB && s11StripOpenQuery);

                // 7. Muscle-memory toggle close: click currently open Trigger B (down + release) -> closes cleanly without bounce!
                runS11Frame(s11CenterB.x, s11CenterB.y, true);
                runS11Frame(s11CenterB.x, s11CenterB.y, false);
                IMGEE_TEST_CHECK(!s11OpenA && !s11OpenB && !s11StripOpenQuery);

                // 8. Next click on B re-opens normally, then clicking outside unlatches cleanly
                runS11Frame(s11CenterB.x, s11CenterB.y, true);
                runS11Frame(s11CenterB.x, s11CenterB.y, false);
                IMGEE_TEST_CHECK(s11OpenB && s11StripOpenQuery);
                runS11Frame(460.0f, 260.0f, true);
                runS11Frame(460.0f, 260.0f, false);
                IMGEE_TEST_CHECK(!s11OpenA && !s11OpenB && !s11StripOpenQuery);

                // 9. Multi-ImGuiContext isolation (state = nullptr internal map keyed per ImGuiContext*)
                runS11Frame(s11CenterA.x, s11CenterA.y, true);
                runS11Frame(s11CenterA.x, s11CenterA.y, false);
                IMGEE_TEST_CHECK(s11OpenA && s11StripOpenQuery);

                ImGuiContext* s11Ctx2 = ImGui::CreateContext();
                ImGui::SetCurrentContext(s11Ctx2);
                {
                    ImGuiIO& io2 = ImGui::GetIO();
                    io2.IniFilename = nullptr;
                    io2.DisplaySize = ImVec2(1280.0f, 720.0f);
                    io2.DeltaTime   = 1.0f / 60.0f;
                    (void)PrepareHeadlessFontAtlas(io2);
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(400.0f, 200.0f), ImGuiCond_Always);
                    ImGui::Begin("MenuStripRegWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar);
                    bool ctx2OpenA = false;
                    if (ImGui::BeginMenuStrip("##s11_strip", &s11Cfg)) {
                        if (ImGui::BeginStripMenu("View", nullptr, true, 84.0f)) {
                            ctx2OpenA = true;
                            ImGui::MenuItem("Other Ctx");
                            ImGui::EndStripMenu();
                        }
                        ImGui::EndMenuStrip();
                    }
                    // ctx2 MUST NOT inherit ctx1's latched open state even with identical window & strip IDs!
                    IMGEE_TEST_CHECK(!ctx2OpenA);
                    IMGEE_TEST_CHECK(!ImGui::IsMenuStripOpen("##s11_strip"));
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }
                ImGui::DestroyContext(s11Ctx2);
                ImGui::SetCurrentContext(ctx);
                // ctx1 strip must remain open & unaffected after ctx2 render/destroy
                runS11Frame(s11CenterA.x, s11CenterA.y, false);
                IMGEE_TEST_CHECK(s11OpenA && s11StripOpenQuery);
                // Cleanly close ctx1 strip
                runS11Frame(460.0f, 260.0f, true);
                runS11Frame(460.0f, 260.0f, false);

                // 10. Recycled ImGuiContext* frame-counter reset guard (_last_frame_seen > cur_frame)
                {
                    ImGui::MenuStripState s11Recycled;
                    s11Recycled.is_latched        = true;
                    s11Recycled.active_menu_id    = 0xBEEFu;
                    s11Recycled.active_menu_index = 2;
                    s11Recycled._last_frame_seen  = ImGui::GetFrameCount() + 100;

                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(320.0f, 120.0f), ImGuiCond_Always);
                    ImGui::Begin("MenuStripRecycledWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    if (ImGui::BeginMenuStrip("##s11_recycled", &s11Cfg, &s11Recycled)) {
                        if (ImGui::BeginStripMenu("Item")) {
                            ImGui::EndStripMenu();
                        }
                        ImGui::EndMenuStrip();
                    }
                    IMGEE_TEST_CHECK(!s11Recycled.is_latched);
                    IMGEE_TEST_CHECK(s11Recycled.active_menu_id == 0u);
                    IMGEE_TEST_CHECK(s11Recycled.active_menu_index == -1);
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }
                ImGui::StyleColorsDark();
            }

            // 7j. ImGee v1.3.0 Markdown Table Metadata Tooltip Overrides Regression Suite:
            //     Verify resize-tooltips=off, tooltips=headers-only, sort-tooltips=off,
            //     header-tooltips=off, grip-tooltip="..." / off, escape decoding (\n, \", \\),
            //     and custom header tooltips on non-sortable static layout tables.
            {
                struct S12TipCapture {
                    std::vector<std::string> tips;
                    bool hasTip(const std::string& sub) const {
                        for (size_t i = 0; i < tips.size(); ++i) {
                            if (tips[i].find(sub) != std::string::npos) return true;
                        }
                        return false;
                    }
                };
                auto runS12Table = [&](const std::string& md, ImGuiTableFlags tblFlags, S12TipCapture& cap) {
                    cap.tips.clear();
                    ImGui::MarkdownConfig s12Cfg;
                    s12Cfg.tableFlags = tblFlags;
                    s12Cfg.userData   = &cap;
                    s12Cfg.tableTooltipCallback = [](ImGuiID, bool, const char* txt, void* ud) {
                        if (txt && txt[0] != '\0') {
                            static_cast<S12TipCapture*>(ud)->tips.push_back(txt);
                        }
                    };
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(600.0f, 320.0f), ImGuiCond_Always);
                    ImGui::Begin("TablePresetTooltipsV13Win", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot s12Snap = StackSnapshot::Capture();
                    ImGui::MarkdownExt(md, &s12Cfg);
                    s12Snap.VerifyBalanced("TablePresetTooltipsV13Win");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                };

                S12TipCapture s12Cap;

                // 1. tooltips=headers-only + escape decoding (\n, \", \\) -> headers fire, NO resize/grip tips!
                const std::string s12HeadersOnlyMd =
                    "| ICAO | Alt |\n"
                    "| :--- | ---: |\n"
                    "| KLAX | FL180 |\n"
                    "<!-- table-preset: tooltips=headers-only tip0=\"**ICAO**\\nAirport \\\"code\\\" \\\\ ref\" -->\n";
                runS12Table(s12HeadersOnlyMd, ImGui::MarkdownConfig().tableFlags, s12Cap);
                IMGEE_TEST_CHECK(s12Cap.hasTip("**ICAO**\nAirport \"code\" \\ ref"));
                IMGEE_TEST_CHECK(s12Cap.hasTip("Sort table by **Alt**"));
                IMGEE_TEST_CHECK(!s12Cap.hasTip("Drag to resize"));

                // 2. sort-tooltips=off + custom grip-tooltip -> only explicit tip0 + custom grip fire (no default sort hint!)
                const std::string s12SortOffMd =
                    "| Fix | Speed |\n"
                    "| :--- | ---: |\n"
                    "| RBL | 250 |\n"
                    "<!-- table-preset: sort-tooltips=off tip0=\"Fix identifier\" grip-tooltip=\"Custom **Grip**\\nReset width\" -->\n";
                runS12Table(s12SortOffMd, ImGui::MarkdownConfig().tableFlags, s12Cap);
                IMGEE_TEST_CHECK(s12Cap.hasTip("Fix identifier"));
                IMGEE_TEST_CHECK(!s12Cap.hasTip("Sort table by **Speed**"));
                IMGEE_TEST_CHECK(s12Cap.hasTip("Custom **Grip**\nReset width"));

                // 3. header-tooltips=off + grip-tooltip=off -> no headers and no right-edge grip, divider still fires
                const std::string s12HdrGripOffMd =
                    "| ColA | ColB |\n"
                    "| :--- | :--- |\n"
                    "| 1 | 2 |\n"
                    "<!-- table-preset: header-tooltips=off grip-tooltip=off -->\n";
                runS12Table(s12HdrGripOffMd, ImGui::MarkdownConfig().tableFlags, s12Cap);
                IMGEE_TEST_CHECK(!s12Cap.hasTip("Sort table by"));
                IMGEE_TEST_CHECK(!s12Cap.hasTip("Drag to resize table width"));
                IMGEE_TEST_CHECK(s12Cap.hasTip("Drag to resize **ColA** column"));

                // 4. Non-sortable static table with col-tooltips (trimmed around '|') + resize-tooltips=off
                const std::string s12StaticMd =
                    "| Metric | Value |\n"
                    "| :--- | ---: |\n"
                    "| FPS | 60 |\n"
                    "<!-- table-preset: resize-tooltips=off col-tooltips=\"  Frame Metric  |  Live Value  \" -->\n";
                const ImGuiTableFlags s12NoSortFlags = ImGui::MarkdownConfig().tableFlags & ~ImGuiTableFlags_Sortable;
                runS12Table(s12StaticMd, s12NoSortFlags, s12Cap);
                IMGEE_TEST_CHECK(s12Cap.tips.size() == 2u);
                IMGEE_TEST_CHECK(s12Cap.tips[0] == "Frame Metric");
                IMGEE_TEST_CHECK(s12Cap.tips[1] == "Live Value");
                IMGEE_TEST_CHECK(!s12Cap.hasTip("Drag to resize"));
            }

            // 7k. ImGee v1.4.0 Interactive Showcase Window (imgee_demo.h) Regression Suite:
            //     Exercises ShowImGeeDemoWindow(&open) and ShowImGeeDemoContent() across all
            //     8 tabs in both Charcoal and Paper Light themes with StackSnapshot checks,
            //     synchronized DocumentViewer theme_index, and Restore Host Style snapshot.
            {
                // Set a recognizable host style sentinel color so Restore Host Style is verified
                ImGui::StyleColorsDark();
                const ImVec4 s13HostSentinel(0.11f, 0.22f, 0.33f, 0.99f);
                ImGui::GetStyle().Colors[ImGuiCol_WindowBg] = s13HostSentinel;

                bool s13Open = true;
                for (int s13ThemePass = 0; s13ThemePass < 2; ++s13ThemePass) {
                    const int s13ThemeIdx = (s13ThemePass == 0) ? 0 : 4; // 0 = Charcoal, 4 = Paper Light
                    for (int s13Tab = 0; s13Tab < 8; ++s13Tab) {
                        ImGeeDemoDetail::GetForcedTabIndex() = s13Tab;
                        ImGui::NewFrame();
                        ImGui::ShowImGeeDemoWindow(&s13Open);

                        // Also verify embedded ShowImGeeDemoContent inside a caller-owned window on tab 0 & tab 6
                        if (s13Tab == 0 || s13Tab == 6) {
                            ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(820.0f, 560.0f), ImGuiCond_Always);
                            ImGui::Begin("ImGeeEmbeddedDemoHostWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot s13Snap = StackSnapshot::Capture();
                            const ImGuiID s13EmbId = ImGui::GetID("##s13_embedded_demo");
                            ImGeeDemoDetail::ImGeeDemoState& s13EmbSt = ImGeeDemoDetail::GetOrCreateDemoState(s13EmbId);
                            if (s13Tab == 0) {
                                ImGeeDemoDetail::ApplyDemoTheme(s13EmbSt, s13ThemeIdx);
                            }
                            ImGui::ShowImGeeDemoContent("##s13_embedded_demo");
                            IMGEE_TEST_CHECK(s13EmbSt.theme_index == s13ThemeIdx);
                            IMGEE_TEST_CHECK(s13EmbSt.doc_state.theme_index == s13ThemeIdx);
                            s13Snap.VerifyBalanced("ImGeeEmbeddedDemoHostWin");
                            ImGui::End();
                        }

                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }
                }

                // Verify RestoreHostStyle restores the original host WindowBg sentinel after Paper Light
                {
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(820.0f, 560.0f), ImGuiCond_Always);
                    ImGui::Begin("ImGeeEmbeddedDemoHostWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                    const ImGuiID s13EmbId = ImGui::GetID("##s13_embedded_demo");
                    ImGeeDemoDetail::ImGeeDemoState& s13EmbSt = ImGeeDemoDetail::GetOrCreateDemoState(s13EmbId);
                    IMGEE_TEST_CHECK(s13EmbSt.has_host_style_snapshot);
                    ImGeeDemoDetail::RestoreHostStyle(s13EmbSt);
                    const ImVec4 restoredBg = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
                    IMGEE_TEST_CHECK(std::fabs(restoredBg.x - s13HostSentinel.x) < 0.001f);
                    IMGEE_TEST_CHECK(std::fabs(restoredBg.y - s13HostSentinel.y) < 0.001f);
                    IMGEE_TEST_CHECK(std::fabs(restoredBg.z - s13HostSentinel.z) < 0.001f);
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }

                ImGeeDemoDetail::GetForcedTabIndex() = -1;
                // Verify v1.5.0 one-shot SetImGeeDemoTab & SetImGeeDemoTheme helpers
                {
                    ImGui::SetImGeeDemoTab(3);
                    ImGui::SetImGeeDemoTheme(4); // Paper Light
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(820.0f, 560.0f), ImGuiCond_Always);
                    ImGui::Begin("ImGeeOneShotDemoWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                    const ImGuiID s13OneShotId = ImGui::GetID("##s13_oneshot_demo");
                    ImGui::ShowImGeeDemoContent("##s13_oneshot_demo");
                    ImGeeDemoDetail::ImGeeDemoState& s13OneShotSt = ImGeeDemoDetail::GetOrCreateDemoState(s13OneShotId);
                    IMGEE_TEST_CHECK(s13OneShotSt.theme_index == 4);
                    IMGEE_TEST_CHECK(s13OneShotSt.doc_state.theme_index == 4);
                    IMGEE_TEST_CHECK(ImGeeDemoDetail::GetPendingTabIndex() == -1);
                    IMGEE_TEST_CHECK(ImGeeDemoDetail::GetPendingThemeIndex() == -1);
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }
                ImGui::StyleColorsDark();
            }

            // 7l. Stationary Tooltip EndStationaryTooltip(const char*) & Zero-Arg EndStationaryTooltip() Regression:
            //     Verifies BeginStationaryTooltip(str_id) + EndStationaryTooltip(str_id) and
            //     BeginStationaryTooltip(str_id) + EndStationaryTooltip() pop the pushed tooltip font,
            //     preserve balanced Dear ImGui stacks, record last_size under caller's hash_A, and
            //     never create an orphan hash_B map entry by re-hashing inside "##TT_<hash_A>".
            {
                ImGui::TimedTooltip::ClearActiveTooltip();
                ImGui::TimedTooltip::Config s14Cfg = ImGui::TimedTooltip::GetConfig();
                s14Cfg.hover_delay_cycles = 6;

                auto s14SetMouse = [&](float mx, float my) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                    io.AddMousePosEvent(mx, my);
                    io.AddMouseButtonEvent(0, false);
#else
                    io.MousePos = ImVec2(mx, my);
                    io.MouseDown[0] = false;
#endif
                };

                auto runS14Case = [&](const char* strId, bool useZeroArgEnd) {
                    ImGui::TimedTooltip::ClearActiveTooltip();
                    ImVec2 btnCenter(0.0f, 0.0f);
                    ImGuiID expectedHashA = 0;
                    ImGuiID wrongHashB = 0;
                    int shownFrames = 0;
                    bool sawFontPushedInside = false;

                    // Frame 0: capture button screen center and caller window's hash_A without hovering
                    s14SetMouse(2.0f, 2.0f);
                    io.DeltaTime = 1.0f / 60.0f;
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(320.0f, 140.0f), ImGuiCond_Always);
                    ImGui::Begin("StationaryEndTooltipTestWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    ImGui::Button("Hover Target");
                    const ImVec2 rMin = ImGui::GetItemRectMin();
                    const ImVec2 rMax = ImGui::GetItemRectMax();
                    btnCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                    expectedHashA = ImGui::GetID(strId);
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();

                    const size_t mapSizeBefore = ImGui::TimedTooltip::GetTooltipStateMap().size();
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap().find(expectedHashA) ==
                                     ImGui::TimedTooltip::GetTooltipStateMap().end());

                    // Hover steadily across dwell + multiple display frames
                    s14SetMouse(btnCenter.x, btnCenter.y);
                    for (int frameIdx = 0; frameIdx < s14Cfg.hover_delay_cycles + 5; ++frameIdx) {
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(320.0f, 140.0f), ImGuiCond_Always);
                        ImGui::Begin("StationaryEndTooltipTestWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot s14Snap = StackSnapshot::Capture();

                        ImGui::Button("Hover Target");
                        if (ImGui::TimedTooltip::BeginStationaryTooltip(strId, &s14Cfg)) {
                            ++shownFrames;
                            wrongHashB = ImGui::GetID(strId);
                            IMGEE_TEST_CHECK(wrongHashB != expectedHashA);
                            if (ImGui::TimedTooltip::GetTooltipStateMap().at(expectedHashA).font_pushed) {
                                sawFontPushedInside = true;
                            }
                            ImGui::TextUnformatted("Stationary tooltip regression test body.");
                            ImGui::Dummy(ImVec2(140.0f, 36.0f));
                            if (useZeroArgEnd) {
                                ImGui::TimedTooltip::EndStationaryTooltip();
                            } else {
                                ImGui::TimedTooltip::EndStationaryTooltip(strId);
                            }
                            IMGEE_TEST_CHECK(!ImGui::TimedTooltip::GetTooltipStateMap().at(expectedHashA).font_pushed);
                        }

                        s14Snap.VerifyBalanced(useZeroArgEnd ? "StationaryEndZeroArg" : "StationaryEndStrId");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }

                    const auto& ttMap = ImGui::TimedTooltip::GetTooltipStateMap();
                    IMGEE_TEST_CHECK(shownFrames >= 3);
                    IMGEE_TEST_CHECK(sawFontPushedInside);
                    IMGEE_TEST_CHECK(wrongHashB != 0 && wrongHashB != expectedHashA);
                    IMGEE_TEST_CHECK(ttMap.find(expectedHashA) != ttMap.end());
                    IMGEE_TEST_CHECK(ttMap.find(wrongHashB) == ttMap.end());
                    IMGEE_TEST_CHECK(ttMap.size() == mapSizeBefore + 1u);
                    const auto& savedState = ttMap.at(expectedHashA);
                    IMGEE_TEST_CHECK(!savedState.font_pushed);
                    IMGEE_TEST_CHECK(savedState.last_size.x >= 35.0f && savedState.last_size.y >= 20.0f);
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::Detail::GetActiveTooltipIdStackMap()[ImGui::GetCurrentContext()].empty());
                    ImGui::TimedTooltip::ClearActiveTooltip();
                };

                runS14Case("s14_str_test", false);
                runS14Case("s14_zero_arg_test", true);
            }

            // 7m. ImGee v1.5.1 Regression Suite:
            //     1. Semantic color aliases (error, critical, warn, ok) in both Markdown & StyledText.
            //     2. Color-aware <u>, <s>, <b>, <i>, <bi> tags (confirming duplicate stub overwrite is gone).
            //     3. Click-only TimedTooltip mode (hover_delay_cycles < 0 never pops on hover/wiggle, opens on click).
            {
                // 1. Semantic color aliases in ParseMarkdownColor & Detail::ParseColor
                ImVec4 colDanger, colError, colCritical, colWarning, colWarn, colSuccess, colOk;
                IMGEE_TEST_CHECK(ImGui::ParseMarkdownColor("danger", colDanger));
                IMGEE_TEST_CHECK(ImGui::ParseMarkdownColor("error", colError));
                IMGEE_TEST_CHECK(ImGui::ParseMarkdownColor("critical", colCritical));
                IMGEE_TEST_CHECK(ImGui::ParseMarkdownColor("warning", colWarning));
                IMGEE_TEST_CHECK(ImGui::ParseMarkdownColor("warn", colWarn));
                IMGEE_TEST_CHECK(ImGui::ParseMarkdownColor("success", colSuccess));
                IMGEE_TEST_CHECK(ImGui::ParseMarkdownColor("ok", colOk));
                IMGEE_TEST_CHECK(std::fabs(colError.x - colDanger.x) < 0.001f && std::fabs(colError.y - colDanger.y) < 0.001f);
                IMGEE_TEST_CHECK(std::fabs(colCritical.x - colDanger.x) < 0.001f && std::fabs(colCritical.y - colDanger.y) < 0.001f);
                IMGEE_TEST_CHECK(std::fabs(colWarn.x - colWarning.x) < 0.001f && std::fabs(colWarn.y - colWarning.y) < 0.001f);
                IMGEE_TEST_CHECK(std::fabs(colOk.x - colSuccess.x) < 0.001f && std::fabs(colOk.y - colSuccess.y) < 0.001f);

                ImU32 stDanger = 0, stError = 0, stCritical = 0, stWarning = 0, stWarn = 0, stSuccess = 0, stOk = 0;
                IMGEE_TEST_CHECK(ImGui::Detail::ParseColor("danger", 6, stDanger));
                IMGEE_TEST_CHECK(ImGui::Detail::ParseColor("error", 5, stError));
                IMGEE_TEST_CHECK(ImGui::Detail::ParseColor("critical", 8, stCritical));
                IMGEE_TEST_CHECK(ImGui::Detail::ParseColor("warning", 7, stWarning));
                IMGEE_TEST_CHECK(ImGui::Detail::ParseColor("warn", 4, stWarn));
                IMGEE_TEST_CHECK(ImGui::Detail::ParseColor("success", 7, stSuccess));
                IMGEE_TEST_CHECK(ImGui::Detail::ParseColor("ok", 2, stOk));
                IMGEE_TEST_CHECK(stError == stDanger);
                IMGEE_TEST_CHECK(stCritical == stDanger);
                IMGEE_TEST_CHECK(stWarn == stWarning);
                IMGEE_TEST_CHECK(stOk == stSuccess);

                // 2. Color-aware <u>, <s>, and <b> tags in MarkdownExt
                {
                    io.DeltaTime = 1.0f / 60.0f;
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(520.0f, 180.0f), ImGuiCond_Always);
                    ImGui::Begin("V151TagColorTestWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot s15Snap = StackSnapshot::Capture();
                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    const int vtx0 = dl->VtxBuffer.Size;
                    const char* kTagMd = "<u #F39C12>Amber Underline</u> <s #22AA55>Green Strike</s> <b #E74C3C>Red Bold</b>";
                    ImGui::MarkdownExt(kTagMd, std::strlen(kTagMd), nullptr, true);
                    const int vtx1 = dl->VtxBuffer.Size;
                    const ImU32 cAmber = IM_COL32(0xF3, 0x9C, 0x12, 0xFF);
                    const ImU32 cGreen = IM_COL32(0x22, 0xAA, 0x55, 0xFF);
                    const ImU32 cRed   = IM_COL32(0xE7, 0x4C, 0x3C, 0xFF);
                    bool sawAmber = false, sawGreen = false, sawRed = false;
                    for (int vi = vtx0; vi < vtx1; ++vi) {
                        if (dl->VtxBuffer[vi].col == cAmber) sawAmber = true;
                        if (dl->VtxBuffer[vi].col == cGreen) sawGreen = true;
                        if (dl->VtxBuffer[vi].col == cRed)   sawRed   = true;
                    }
                    IMGEE_TEST_CHECK(sawAmber);
                    IMGEE_TEST_CHECK(sawGreen);
                    IMGEE_TEST_CHECK(sawRed);
                    s15Snap.VerifyBalanced("V151TagColorTestWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }

                // 3. Click-only TimedTooltip (hover_delay_cycles = -1)
                {
                    ImGui::TimedTooltip::ClearActiveTooltip();
                    ImGui::TimedTooltip::Config s15ClickOnlyCfg = ImGui::TimedTooltip::GetConfig();
                    s15ClickOnlyCfg.hover_delay_cycles = -1;
                    s15ClickOnlyCfg.max_display_cycles = 600;

                    auto s15SetMouse = [&](float mx, float my, bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                        io.AddMousePosEvent(mx, my);
                        io.AddMouseButtonEvent(0, down);
#else
                        io.MousePos = ImVec2(mx, my);
                        io.MouseDown[0] = down;
#endif
                    };

                    ImGuiID s15Id = 0;
                    // Hover for 35 frames (including micro-wiggles) -> must NEVER auto-display
                    for (int f = 0; f < 35; ++f) {
                        s15SetMouse(100.0f + static_cast<float>(f % 4) * 3.0f, 100.0f, false);
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(320.0f, 120.0f), ImGuiCond_Always);
                        ImGui::Begin("V151ClickOnlyTipWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        s15Id = ImGui::GetID("##s15_click_only_tip");
                        const bool shown = ImGui::TimedTooltip::TextMDProxy(s15Id, true, &s15ClickOnlyCfg, "%s", "Click-only tooltip.");
                        IMGEE_TEST_CHECK(!shown);
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }
                    IMGEE_TEST_CHECK(!ImGui::TimedTooltip::GetTooltipStateMap().at(s15Id).is_displayed);

                    // Simulate click-to-toggle ON -> must open immediately
                    {
                        s15SetMouse(100.0f, 100.0f, false);
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(320.0f, 120.0f), ImGuiCond_Always);
                        ImGui::Begin("V151ClickOnlyTipWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        ImGui::TimedTooltip::HandleTooltipClick(s15Id, true, true);
                        const bool shown = ImGui::TimedTooltip::TextMDProxy(s15Id, true, &s15ClickOnlyCfg, "%s", "Click-only tooltip.");
                        IMGEE_TEST_CHECK(shown);
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }

                    // Simulate click-to-toggle OFF, then hover + wiggle 20 frames -> must stay hidden
                    {
                        s15SetMouse(100.0f, 100.0f, false);
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(320.0f, 120.0f), ImGuiCond_Always);
                        ImGui::Begin("V151ClickOnlyTipWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        ImGui::TimedTooltip::HandleTooltipClick(s15Id, true, true);
                        const bool shown = ImGui::TimedTooltip::TextMDProxy(s15Id, true, &s15ClickOnlyCfg, "%s", "Click-only tooltip.");
                        IMGEE_TEST_CHECK(!shown);
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }
                    for (int f = 0; f < 20; ++f) {
                        s15SetMouse(100.0f + static_cast<float>(f % 5) * 4.0f, 100.0f, false);
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(320.0f, 120.0f), ImGuiCond_Always);
                        ImGui::Begin("V151ClickOnlyTipWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        const bool shown = ImGui::TimedTooltip::TextMDProxy(s15Id, true, &s15ClickOnlyCfg, "%s", "Click-only tooltip.");
                        IMGEE_TEST_CHECK(!shown);
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }
                    ImGui::TimedTooltip::ClearActiveTooltip();
                }

                // 4. Python fenced code block syntax highlighting (python / py / python3):
                {
                    io.DeltaTime = 1.0f / 60.0f;
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(520.0f, 280.0f), ImGuiCond_Always);
                    ImGui::Begin("V151PythonCodeWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    ImDrawList* pyDl = ImGui::GetWindowDrawList();
                    const int pyVtxBefore = pyDl->VtxBuffer.Size;
                    const char* pyMd =
                        "```python\n"
                        "# Heading comment\n"
                        "def greet(name):\n"
                        "    return \"hi\"  # trailing comment\n"
                        "```\n"
                        "```py\n"
                        "if True:\n"
                        "    pass\n"
                        "```\n"
                        "```python3\n"
                        "async def run():\n"
                        "    yield None\n"
                        "```\n";
                    ImGui::Markdown::Text(pyMd);
                    // Also smoke-test DefaultRenderCodeLine with is_python = true directly:
                    ImGui::DefaultRenderCodeLine("for x in items:  # loop", false, false, -FLT_MAX, 1.0f, true);
                    bool sawPyKeyword = false;
                    bool sawPyComment = false;
                    bool sawPyChipBg = false;
                    bool sawPyChipFg = false;
                    for (int pyIdx = pyVtxBefore; pyIdx < pyDl->VtxBuffer.Size; ++pyIdx) {
                        const ImU32 pyCol = pyDl->VtxBuffer[pyIdx].col;
                        if (pyCol == IM_COL32(198, 120, 221, 255)) sawPyKeyword = true;
                        if (pyCol == IM_COL32(106, 153, 85, 255)) sawPyComment = true;
                        if (pyCol == IM_COL32(52, 101, 164, 230)) sawPyChipBg = true;
                        if (pyCol == IM_COL32(255, 222, 87, 255)) sawPyChipFg = true;
                    }
                    IMGEE_TEST_CHECK(sawPyKeyword);
                    IMGEE_TEST_CHECK(sawPyComment);
                    IMGEE_TEST_CHECK(sawPyChipBg);
                    IMGEE_TEST_CHECK(sawPyChipFg);
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }

                // -------------------------------------------------------------
                // 7n. v1.5.2 Precision Modifier Tests (Shift / KeyCtrl / KeySuper)
                //     on Rotary Knobs (wheel & drag) and Mouse-Wheel Sliders (float & int)
                // -------------------------------------------------------------
                {
                    bool prevModMouseDown = false;
                    auto setModsAndWheel = [&](ImVec2 pos, float wheelY, bool mouseDown) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        io.AddMousePosEvent(pos.x, pos.y);
                        if (mouseDown != prevModMouseDown) {
                            io.AddMouseButtonEvent(0, mouseDown);
                            prevModMouseDown = mouseDown;
                        }
                        if (wheelY != 0.0f) io.AddMouseWheelEvent(0.0f, wheelY);
#else
                        io.MousePos = pos;
                        io.MouseDown[0] = mouseDown;
                        prevModMouseDown = mouseDown;
                        io.MouseWheel = wheelY;
#endif
                    };

                    // 1. Capture exact screen centers of Knob, Float Slider, and Int Sliders
                    ImVec2 knobCenter(0.0f, 0.0f);
                    ImVec2 sliderFloatCenter(0.0f, 0.0f);
                    ImVec2 sliderInt4Center(0.0f, 0.0f);
                    ImVec2 sliderInt1Center(0.0f, 0.0f);
                    float modKnobVal = 0.50f;
                    float modSliderF = 0.50f;
                    int modSliderI4 = 50;
                    int modSliderI1 = 50;

                    auto renderModFrame = [&](ImVec2 pos, float wheelY, bool shiftOn, bool ctrlOn, bool superOn, bool mouseDown = false, float dt = 1.0f / 60.0f) {
                        setModsAndWheel(pos, wheelY, mouseDown);
                        io.DeltaTime = dt;
                        ImGui::NewFrame();
                        // Populate live modifier flags directly (matching host XPLMGetModifierKeys() / ImGuiIO contract)
                        io.KeyShift = shiftOn;
                        io.KeyCtrl = ctrlOn;
                        io.KeySuper = superOn;
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(420.0f, 320.0f), ImGuiCond_Always);
                        ImGui::Begin("V152ModifierTestWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);

                        ImGui::Knob("ModKnob##v152", &modKnobVal, 0.0f, 1.0f, "%.3f", 20.0f, 0.04f);
                        {
                            ImVec2 rMin = ImGui::GetItemRectMin();
                            ImVec2 rMax = ImGui::GetItemRectMax();
                            knobCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                        }

                        ImGui::SetNextItemWidth(200.0f);
                        ImGui::MouseWheelSlider("ModSliderF##v152", &modSliderF, 0.0f, 1.0f, "%.3f", 0, 0.04f);
                        {
                            ImVec2 rMin = ImGui::GetItemRectMin();
                            ImVec2 rMax = ImGui::GetItemRectMax();
                            sliderFloatCenter = ImVec2(rMin.x + 100.0f, (rMin.y + rMax.y) * 0.5f);
                        }

                        ImGui::SetNextItemWidth(200.0f);
                        ImGui::MouseWheelSlider("ModSliderI4##v152", &modSliderI4, 0, 100, "%d", 0, 4.0f);
                        {
                            ImVec2 rMin = ImGui::GetItemRectMin();
                            ImVec2 rMax = ImGui::GetItemRectMax();
                            sliderInt4Center = ImVec2(rMin.x + 100.0f, (rMin.y + rMax.y) * 0.5f);
                        }

                        ImGui::SetNextItemWidth(200.0f);
                        ImGui::MouseWheelSlider("ModSliderI1##v152", &modSliderI1, 0, 100, "%d", 0, 1.0f);
                        {
                            ImVec2 rMin = ImGui::GetItemRectMin();
                            ImVec2 rMax = ImGui::GetItemRectMax();
                            sliderInt1Center = ImVec2(rMin.x + 100.0f, (rMin.y + rMax.y) * 0.5f);
                        }

                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    };

                    // Warm up layout to learn exact hit rectangles
                    renderModFrame(ImVec2(10.0f, 10.0f), 0.0f, false, false, false);
                    renderModFrame(ImVec2(10.0f, 10.0f), 0.0f, false, false, false);

                    // 2. Knob wheel scaling: normal (1x = +0.04), Shift (0.25x = +0.01), Ctrl (4x = +0.16), Super (4x = +0.16)
                    modKnobVal = 0.50f;
                    renderModFrame(knobCenter, 0.0f, false, false, false);
                    renderModFrame(knobCenter, 1.0f, false, false, false);
                    IMGEE_TEST_CHECK(std::fabs(modKnobVal - 0.54f) < 0.001f);

                    modKnobVal = 0.50f;
                    renderModFrame(knobCenter, 1.0f, true, false, false);
                    IMGEE_TEST_CHECK(std::fabs(modKnobVal - 0.51f) < 0.001f);

                    modKnobVal = 0.50f;
                    renderModFrame(knobCenter, 1.0f, false, true, false);
                    IMGEE_TEST_CHECK(std::fabs(modKnobVal - 0.66f) < 0.001f);

                    modKnobVal = 0.50f;
                    renderModFrame(knobCenter, 1.0f, false, false, true);
                    IMGEE_TEST_CHECK(std::fabs(modKnobVal - 0.66f) < 0.001f);

                    // 3. Knob drag scaling: normal (+0.10) vs Shift (0.1x = +0.01) vs Ctrl/Super (2.0x = +0.20)
                    // Press with neutral modifiers so macOS ConfigMacOSXBehaviors does not remap Super+LeftClick to RightClick.
                    auto runKnobDrag = [&](bool shiftOn, bool ctrlOn, bool superOn) -> float {
                        modKnobVal = 0.50f;
                        renderModFrame(knobCenter, 0.0f, false, false, false, false, 0.5f);
                        renderModFrame(knobCenter, 0.0f, false, false, false, true, 1.0f / 60.0f);
                        renderModFrame(ImVec2(knobCenter.x + 12.0f, knobCenter.y), 0.0f, shiftOn, ctrlOn, superOn, true, 1.0f / 60.0f);
                        const float deltaVal = modKnobVal - 0.50f;
                        renderModFrame(ImVec2(knobCenter.x + 12.0f, knobCenter.y), 0.0f, false, false, false, false, 0.5f);
                        return deltaVal;
                    };
                    const float knobDragNormal = runKnobDrag(false, false, false);
                    const float knobDragShift  = runKnobDrag(true,  false, false);
                    const float knobDragCtrl   = runKnobDrag(false, true,  false);
                    const float knobDragSuper  = runKnobDrag(false, false, true);
                    IMGEE_TEST_CHECK(std::fabs(knobDragNormal - 0.10f) < 0.002f);
                    IMGEE_TEST_CHECK(std::fabs(knobDragShift  - 0.01f) < 0.002f);
                    IMGEE_TEST_CHECK(std::fabs(knobDragCtrl   - 0.20f) < 0.002f);
                    IMGEE_TEST_CHECK(std::fabs(knobDragSuper  - 0.20f) < 0.002f);

                    // 4. Float MouseWheelSlider scaling: normal (+0.04), Shift (+0.01), Ctrl (+0.16), Super (+0.16)
                    modSliderF = 0.50f;
                    renderModFrame(sliderFloatCenter, 0.0f, false, false, false);
                    renderModFrame(sliderFloatCenter, 1.0f, false, false, false);
                    IMGEE_TEST_CHECK(std::fabs(modSliderF - 0.54f) < 0.001f);

                    modSliderF = 0.50f;
                    renderModFrame(sliderFloatCenter, 1.0f, true, false, false);
                    IMGEE_TEST_CHECK(std::fabs(modSliderF - 0.51f) < 0.001f);

                    modSliderF = 0.50f;
                    renderModFrame(sliderFloatCenter, 1.0f, false, true, false);
                    IMGEE_TEST_CHECK(std::fabs(modSliderF - 0.66f) < 0.001f);

                    modSliderF = 0.50f;
                    renderModFrame(sliderFloatCenter, 1.0f, false, false, true);
                    IMGEE_TEST_CHECK(std::fabs(modSliderF - 0.66f) < 0.001f);

                    // 5. Int MouseWheelSlider (step=4): normal (+4), Shift (+1), Ctrl (+16), Super (+16)
                    ImGui::ClearWheelGestureLock();
                    modSliderI4 = 50;
                    renderModFrame(sliderInt4Center, 0.0f, false, false, false);
                    renderModFrame(sliderInt4Center, 1.0f, false, false, false);
                    IMGEE_TEST_CHECK(modSliderI4 == 54);

                    modSliderI4 = 50;
                    renderModFrame(sliderInt4Center, 1.0f, true, false, false);
                    IMGEE_TEST_CHECK(modSliderI4 == 51);

                    modSliderI4 = 50;
                    renderModFrame(sliderInt4Center, 1.0f, false, true, false);
                    IMGEE_TEST_CHECK(modSliderI4 == 66);

                    modSliderI4 = 50;
                    renderModFrame(sliderInt4Center, 1.0f, false, false, true);
                    IMGEE_TEST_CHECK(modSliderI4 == 66);

                    // 6. Int MouseWheelSlider (step=1): Shift still steps by +1 (no stall), Super steps by +4
                    ImGui::ClearWheelGestureLock();
                    modSliderI1 = 50;
                    renderModFrame(sliderInt1Center, 0.0f, false, false, false);
                    renderModFrame(sliderInt1Center, 1.0f, true, false, false);
                    IMGEE_TEST_CHECK(modSliderI1 == 51);

                    modSliderI1 = 50;
                    renderModFrame(sliderInt1Center, 1.0f, false, false, true);
                    IMGEE_TEST_CHECK(modSliderI1 == 54);

                    // Reset modifiers & mouse state cleanly
                    renderModFrame(ImVec2(10.0f, 10.0f), 0.0f, false, false, false, false);
                }

                // -------------------------------------------------------------
                // 7o. v1.5.2 MarkdownExt Font-Role & Default Config Inheritance
                // -------------------------------------------------------------
                {
                    struct FontSpy {
                        ImFont* seenRegular    = nullptr;
                        ImFont* seenBold       = nullptr;
                        ImFont* seenItalic     = nullptr;
                        ImFont* seenBoldItalic = nullptr;
                        ImFont* seenMono       = nullptr;
                        ImFont* seenH1         = nullptr;
                        ImFont* seenH1Fmt      = nullptr;
                    };
                    FontSpy spyA;
                    ImGui::ClearFontRoles();
                    ImGui::SetDefaultMarkdownConfig(nullptr);
                    ImGui::SetFontRole(ImGui::ImFontRole::Regular,    atlasFonts.regular16);
                    ImGui::SetFontRole(ImGui::ImFontRole::Bold,       atlasFonts.bold16);
                    ImGui::SetFontRole(ImGui::ImFontRole::Italic,     atlasFonts.small9);
                    ImGui::SetFontRole(ImGui::ImFontRole::BoldItalic, atlasFonts.wideBold24);
                    ImGui::SetFontRole(ImGui::ImFontRole::Monospace,  atlasFonts.compact12);
                    ImGui::SetFontRole(ImGui::ImFontRole::Heading1,   atlasFonts.wideBold24);

                    io.DeltaTime = 1.0f / 60.0f;
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(420.0f, 200.0f), ImGuiCond_Always);
                    ImGui::Begin("V152MdFontRoleWin", nullptr, ImGuiWindowFlags_NoSavedSettings);

                    // Case 1: Blank MarkdownConfig inherits all font slots from ImFontRole
                    ImGui::MarkdownConfig blankMdCfg;
                    blankMdCfg.userData = &spyA;
                    blankMdCfg.formatCallback = [](const ImGui::MarkdownFormatInfo& info, bool start) {
                        if (start && info.config && info.config->userData) {
                            FontSpy* s = static_cast<FontSpy*>(info.config->userData);
                            s->seenRegular    = info.config->regularFont;
                            s->seenBold       = info.config->boldFont;
                            s->seenItalic     = info.config->italicFont;
                            s->seenBoldItalic = info.config->boldItalicFont;
                            s->seenMono       = info.config->monoFont;
                            s->seenH1         = info.config->h1Font;
                            s->seenH1Fmt      = info.config->headingFormats[0].font;
                        }
                        ImGui::defaultMarkdownFormatCallback(info, start);
                    };
                    const char* mdFontSample = "# H1\n_hello_ **bold** ***bi*** `mono`";
                    ImGui::MarkdownExt(mdFontSample, std::strlen(mdFontSample), &blankMdCfg, true);
                    IMGEE_TEST_CHECK(spyA.seenRegular    == atlasFonts.regular16);
                    IMGEE_TEST_CHECK(spyA.seenBold       == atlasFonts.bold16);
                    IMGEE_TEST_CHECK(spyA.seenItalic     == atlasFonts.small9);
                    IMGEE_TEST_CHECK(spyA.seenBoldItalic == atlasFonts.wideBold24);
                    IMGEE_TEST_CHECK(spyA.seenMono       == atlasFonts.compact12);
                    IMGEE_TEST_CHECK(spyA.seenH1         == atlasFonts.wideBold24);
                    IMGEE_TEST_CHECK(spyA.seenH1Fmt      == atlasFonts.wideBold24);

                    // Case 2: GetDefaultMarkdownConfig() takes priority over ImFontRole, while null slots still fall back to ImFontRole
                    ImGui::MarkdownConfig defaultOverrideCfg;
                    defaultOverrideCfg.italicFont = atlasFonts.baseline14;
                    ImGui::SetDefaultMarkdownConfig(&defaultOverrideCfg);
                    FontSpy spyB;
                    blankMdCfg.userData = &spyB;
                    ImGui::MarkdownExt(mdFontSample, std::strlen(mdFontSample), &blankMdCfg, true);
                    IMGEE_TEST_CHECK(spyB.seenItalic     == atlasFonts.baseline14);
                    IMGEE_TEST_CHECK(spyB.seenBold       == atlasFonts.bold16);
                    IMGEE_TEST_CHECK(spyB.seenBoldItalic == atlasFonts.wideBold24);

                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();

                    ImGui::SetDefaultMarkdownConfig(nullptr);
                    ImGui::ClearFontRoles();
                }

                // -------------------------------------------------------------
                // 7p. v1.5.3 StyledTextWrapped Native XML-Only Wrapping (Zero Markdown Parsing)
                // -------------------------------------------------------------
                {
                    ImGui::ClearFontRoles();
                    ImGui::SetFontRole(ImGui::ImFontRole::Regular,   atlasFonts.regular16);
                    ImGui::SetFontRole(ImGui::ImFontRole::Italic,    atlasFonts.small9);
                    ImGui::SetFontRole(ImGui::ImFontRole::Bold,      atlasFonts.wideBold24);
                    ImGui::SetFontRole(ImGui::ImFontRole::Monospace, atlasFonts.compact12);
                    ImGui::MarkdownConfig mdGuardCfg;
                    mdGuardCfg.regularFont = atlasFonts.regular16;
                    mdGuardCfg.italicFont  = atlasFonts.small9;
                    mdGuardCfg.boldFont    = atlasFonts.wideBold24;
                    ImGui::SetDefaultMarkdownConfig(&mdGuardCfg);

                    io.DeltaTime = 1.0f / 60.0f;
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(520.0f, 640.0f), ImGuiCond_Always);
                    ImGui::Begin("V153StyledWrapWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot stWrapSnap = StackSnapshot::Capture();

                    // 1. Literal Markdown syntax check: _Styled_ and **Bold** must render literally
                    //    in regular16 (identical width & height to literal CalcTextSize, NEVER small9 or wideBold24)
                    const char* litSample = "_Styled_ and **Bold** sim/cockpit2/gauges_0";
                    const float expectedLitW = ImGui::CalcTextSize(litSample).x;
                    const float litStartX = ImGui::GetCursorScreenPos().x;
                    const float litStartY = ImGui::GetCursorScreenPos().y;
                    ImGui::StyledTextWrapped("%s", litSample);
                    const float litEndX = ImGui::GetItemRectMax().x;
                    const float litEndY = ImGui::GetCursorScreenPos().y;
                    IMGEE_TEST_CHECK(std::fabs((litEndX - litStartX) - expectedLitW) < 1.0f);
                    // Must stay single line at regular16 height (not blown up to wideBold24)
                    IMGEE_TEST_CHECK((litEndY - litStartY) < 24.0f);

                    // 2. Native word- and capsule-aware wrapping under PushTextWrapPos(150px)
                    const float wrapStartY = ImGui::GetCursorScreenPos().y;
                    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 150.0f);
                    ImGui::StyledTextWrapped(
                        "Wrapped _Styled_ and **Bold** with <color=cyan>tag</color> "
                        "and <b>XMLBold</b> <badge=success>OK</badge> <pill=info>NAV</pill> "
                        "<kbd>Ctrl+F</kbd> <icon gear />");
                    ImGui::PopTextWrapPos();
                    const float wrapEndY = ImGui::GetCursorScreenPos().y;
                    // Must wrap across multiple lines (>= 3 line heights)
                    IMGEE_TEST_CHECK((wrapEndY - wrapStartY) >= ImGui::GetTextLineHeight() * 2.5f);

                    // 3. Narrow child window wrapping without explicit PushTextWrapPos
                    float childWrapHeight = 0.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19100)
                    if (ImGui::BeginChild("##v153_narrow_child", ImVec2(140.0f, 120.0f), ImGuiChildFlags_Borders))
#else
                    if (ImGui::BeginChild("##v153_narrow_child", ImVec2(140.0f, 120.0f), true))
#endif
                    {
                        const float cStartY = ImGui::GetCursorScreenPos().y;
                        ImGui::StyledTextWrapped("Wrapped _Styled_ and **Bold** with <color=cyan>tag</color>");
                        childWrapHeight = ImGui::GetCursorScreenPos().y - cStartY;
                    }
                    ImGui::EndChild();
                    IMGEE_TEST_CHECK(childWrapHeight >= ImGui::GetTextLineHeight() * 2.0f);

                    // 4. Search highlight hook preserved across wrapped lines
                    ImDrawList* stWrapDl = ImGui::GetWindowDrawList();
                    const int vtxNoSearchBefore = stWrapDl->VtxBuffer.Size;
                    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 140.0f);
                    ImGui::StyledTextWrapped("Find _Styled_ token across wrapped <color=cyan>_Styled_</color> lines.");
                    ImGui::PopTextWrapPos();
                    const int vtxNoSearchCount = stWrapDl->VtxBuffer.Size - vtxNoSearchBefore;

                    std::vector<float> stWrapMatchYs;
                    ImGui::MarkdownDetail::MarkdownSearchContext stWrapSearchCtx;
                    stWrapSearchCtx.query         = "_Styled_";
                    stWrapSearchCtx.queryLen      = 8u;
                    stWrapSearchCtx.caseSensitive = false;
                    stWrapSearchCtx.activeIndex   = 0;
                    stWrapSearchCtx.matchLocalYs  = &stWrapMatchYs;
                    const int vtxWithSearchBefore = stWrapDl->VtxBuffer.Size;
                    {
                        ImGui::MarkdownDetail::ScopedMarkdownSearchContext sc(&stWrapSearchCtx);
                        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 140.0f);
                        ImGui::StyledTextWrapped("Find _Styled_ token across wrapped <color=cyan>_Styled_</color> lines.");
                        ImGui::PopTextWrapPos();
                    }
                    const int vtxWithSearchCount = stWrapDl->VtxBuffer.Size - vtxWithSearchBefore;
                    IMGEE_TEST_CHECK(stWrapSearchCtx.matchCount == 2);
                    IMGEE_TEST_CHECK(stWrapMatchYs.size() == 2u);
                    IMGEE_TEST_CHECK(vtxWithSearchCount > vtxNoSearchCount);

                    stWrapSnap.VerifyBalanced("V153StyledWrapWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();

                    ImGui::SetDefaultMarkdownConfig(nullptr);
                    ImGui::ClearFontRoles();
                }

                // -------------------------------------------------------------
                // 7q. v1.5.3 Community Bugfixes (Peter Buckner):
                //     1. DocViewer [Aa] Match Case toggle balanced PushStyleColor/PopStyleColor
                //     2. Markdown image tooltip emits alt text ("Radar"), not raw link ("avionics_beacon")
                // -------------------------------------------------------------
                {
                    // 1. DocViewer [Aa] toggle OFF -> ON and ON -> OFF
                    ImGui::DocumentViewerState dvCaseState;
                    dvCaseState.search_open           = true;
                    dvCaseState.search_case_sensitive = false;
                    std::snprintf(dvCaseState.search_query, sizeof(dvCaseState.search_query), "%s", "Alpha");

                    ImGui::DocumentViewerConfig dvCaseCfg;
                    dvCaseCfg.showHeaderRow1 = false;
                    dvCaseCfg.showHeaderRow2 = false;
                    dvCaseCfg.showFooter     = false;
                    const char* dvCaseDoc = "# Alpha\nalpha ALPHA";
                    const size_t dvCaseDocLen = std::strlen(dvCaseDoc);

                    ImVec2 caseBtnCenter(0.0f, 0.0f);
                    bool dvPrevDown = false;
                    auto runDvCaseFrame = [&](ImVec2 mousePos, bool mouseDown) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        io.AddMousePosEvent(mousePos.x, mousePos.y);
                        if (mouseDown != dvPrevDown) {
                            io.AddMouseButtonEvent(0, mouseDown);
                            dvPrevDown = mouseDown;
                        }
#else
                        io.MousePos     = mousePos;
                        io.MouseDown[0] = mouseDown;
                        dvPrevDown      = mouseDown;
#endif
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(560.0f, 220.0f), ImGuiCond_Always);
                        ImGui::Begin("V153DocCaseToggleWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot dvSnap = StackSnapshot::Capture();

                        // Compute exact screen center of "Aa##dv_search_case" before rendering DocumentViewer
                        const ImVec2 barPos    = ImGui::GetCursorScreenPos();
                        const float barAvailW  = ImGui::GetContentRegionAvail().x;
                        const float counterW   = (std::max)(58.0f, ImGui::CalcTextSize("999 / 999").x + 10.0f);
                        const float stepBtnW   = 24.0f;
                        const float caseBtnW   = (std::max)(28.0f, ImGui::CalcTextSize("Aa").x + 10.0f);
                        const float closeBtnW  = 24.0f;
                        const float controlsW  = counterW + 4.0f + stepBtnW + 2.0f + stepBtnW + 6.0f + caseBtnW + 4.0f + closeBtnW;
                        const float inputW     = (barAvailW - controlsW - 8.0f < 96.0f) ? 96.0f
                                               : ((barAvailW - controlsW - 8.0f > 340.0f) ? 340.0f : (barAvailW - controlsW - 8.0f));
                        const float caseX      = barPos.x + inputW + 6.0f + counterW + 4.0f + stepBtnW + 2.0f + stepBtnW + 6.0f;
                        caseBtnCenter = ImVec2(caseX + caseBtnW * 0.5f, barPos.y + ImGui::GetFrameHeight() * 0.5f);

                        (void)ImGui::DocumentViewer("##v153_case_dv", dvCaseDoc, dvCaseDocLen, dvCaseState, &dvCaseCfg, ImVec2(0.0f, 160.0f));
                        dvSnap.VerifyBalanced("V153DocCaseToggleWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    };

                    // Warm up layout to capture exact [Aa] button center
                    runDvCaseFrame(ImVec2(10.0f, 10.0f), false);
                    // Hover -> Click OFF -> ON
                    runDvCaseFrame(caseBtnCenter, false);
                    runDvCaseFrame(caseBtnCenter, true);
                    runDvCaseFrame(caseBtnCenter, false);
                    IMGEE_TEST_CHECK(dvCaseState.search_case_sensitive == true);
                    // Hover -> Click ON -> OFF
                    runDvCaseFrame(caseBtnCenter, true);
                    runDvCaseFrame(caseBtnCenter, false);
                    IMGEE_TEST_CHECK(dvCaseState.search_case_sensitive == false);

                    // 2. Markdown image tooltip emits alt text ("Radar"), not raw link ("avionics_beacon")
                    static std::string s_CapturedImgTip;
                    s_CapturedImgTip.clear();
                    auto prevTipFn = ImGui::MarkdownDetail::GetMarkdownTooltipFn();
                    ImGui::MarkdownDetail::GetMarkdownTooltipFn() = [](ImGuiID, bool, const char* txt, float, int, bool) -> bool {
                        if (txt) s_CapturedImgTip = txt;
                        return true;
                    };

                    ImGui::MarkdownConfig imgTipCfg;
                    imgTipCfg.enableImageLightbox = false;
                    imgTipCfg.showImageCaptions   = false;
                    imgTipCfg.tooltipCallback     = &ImGui::defaultMarkdownTooltipCallback;
                    imgTipCfg.imageCallback = [](ImGui::MarkdownLinkCallbackData) -> ImGui::MarkdownImageData {
                        ImGui::MarkdownImageData img;
                        img.isValid     = true;
                        img.user_texture_id = (ImTextureID)(uintptr_t)42;
                        img.size        = ImVec2(48.0f, 48.0f);
                        return img;
                    };

                    const char* imgTipMd = "![Radar](avionics_beacon)";
                    ImVec2 imgCenter(0.0f, 0.0f);
                    for (int pass = 0; pass < 2; ++pass) {
                        const ImVec2 mPos = (pass == 0) ? ImVec2(10.0f, 10.0f) : imgCenter;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        io.AddMousePosEvent(mPos.x, mPos.y);
#else
                        io.MousePos = mPos;
#endif
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(320.0f, 180.0f), ImGuiCond_Always);
                        ImGui::Begin("V153ImgTipWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        const ImVec2 p0 = ImGui::GetCursorScreenPos();
                        imgCenter = ImVec2(p0.x + 24.0f, p0.y + 24.0f);
                        ImGui::MarkdownExt(imgTipMd, std::strlen(imgTipMd), &imgTipCfg, true);
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }
                    IMGEE_TEST_CHECK(s_CapturedImgTip == "Radar");

                    // Also verify empty alt text gracefully falls back to raw link
                    s_CapturedImgTip.clear();
                    {
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(240.0f, 100.0f), ImGuiCond_Always);
                        ImGui::Begin("V153ImgTipFallbackWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        ImGui::MarkdownTooltipCallbackData emptyAltData;
                        emptyAltData.linkData.text       = "";
                        emptyAltData.linkData.textLength = 0;
                        emptyAltData.linkData.link       = "avionics_beacon";
                        emptyAltData.linkData.linkLength = 15;
                        emptyAltData.linkData.isImage    = true;
                        emptyAltData.linkIcon            = nullptr;
                        ImGui::defaultMarkdownTooltipCallback(emptyAltData);
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }
                    IMGEE_TEST_CHECK(s_CapturedImgTip == "avionics_beacon");

                    ImGui::MarkdownDetail::GetMarkdownTooltipFn() = prevTipFn;
                }

                // -------------------------------------------------------------
                // 7r. v1.5.4 TimedTooltip Default-Priority Yield, Same-Frame Guard,
                //     and CopyButton Explicit Tooltip Parameter
                // -------------------------------------------------------------
                {
                    ImGui::TimedTooltip::ClearActiveTooltip();
                    ImGui::TimedTooltip::TooltipConfig tt154Cfg = ImGui::TimedTooltip::GetConfig();
                    tt154Cfg.hover_delay_cycles         = 6;
                    tt154Cfg.max_display_cycles         = 200;
                    tt154Cfg.grace_period_cycles        = 4;
                    tt154Cfg.suppress_after_interaction = false;
                    ImGui::TimedTooltip::SetDefaultTooltipConfig(&tt154Cfg);

                    bool tt154PrevDown = false;
                    auto setTt154Mouse = [&](ImVec2 pos, bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        io.AddMousePosEvent(pos.x, pos.y);
                        if (down != tt154PrevDown) {
                            io.AddMouseButtonEvent(0, down);
                            tt154PrevDown = down;
                        }
#else
                        io.MousePos     = pos;
                        io.MouseDown[0] = down;
                        tt154PrevDown   = down;
#endif
                    };

                    // 1. CopyButton + trailing TimedTooltip::TextMD("Custom caller tip")
                    {
                        ImVec2 cbCenter(0.0f, 0.0f);
                        ImGuiID cbId = 0;
                        bool trailingShown = false;

                        auto runOverrideFrame = [&](ImVec2 mPos, bool down) {
                            setTt154Mouse(mPos, down);
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(320.0f, 140.0f), ImGuiCond_Always);
                            ImGui::Begin("V154CopyOverrideWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            (void)ImGui::CopyButton("##v154_cb_override", "payload");
                            cbId = ImGui::GetItemID();
                            {
                                ImVec2 rMin = ImGui::GetItemRectMin();
                                ImVec2 rMax = ImGui::GetItemRectMax();
                                cbCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            trailingShown = ImGui::TimedTooltip::TextMD("Custom caller tip");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        // Frame 1 unhovered warm-up (registers caller_override_frame before hover)
                        runOverrideFrame(ImVec2(10.0f, 10.0f), false);
                        IMGEE_TEST_CHECK(cbId != 0);

                        // Hover frames 1..5 -> must tick ONCE per frame and NOT display early
                        for (int f = 1; f <= 5; ++f) {
                            runOverrideFrame(cbCenter, false);
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(cbId);
                            IMGEE_TEST_CHECK(st.hover_cycles == f);
                            IMGEE_TEST_CHECK(!trailingShown);
                            IMGEE_TEST_CHECK(!st.is_displayed);
                        }
                        // Frame 6 -> must pop on exact dwell frame with ONLY "Custom caller tip"
                        runOverrideFrame(cbCenter, false);
                        {
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(cbId);
                            IMGEE_TEST_CHECK(trailingShown);
                            IMGEE_TEST_CHECK(st.is_displayed);
                            IMGEE_TEST_CHECK(st.hover_cycles == 6);
                            IMGEE_TEST_CHECK(st.display_cycles == 1);
                            IMGEE_TEST_CHECK(st.last_text_hash == ImHashStr("Custom caller tip"));
                        }
                        ImGui::TimedTooltip::ClearActiveTooltip();
                    }

                    // 2. CopyButton with tooltip = "" -> zero tooltip even after 60 hovered frames
                    {
                        ImVec2 silentCenter(0.0f, 0.0f);
                        ImGuiID silentId = 0;
                        auto runSilentFrame = [&](ImVec2 mPos) {
                            setTt154Mouse(mPos, false);
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(320.0f, 140.0f), ImGuiCond_Always);
                            ImGui::Begin("V154CopySilentWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            (void)ImGui::CopyButton("##v154_cb_silent", "payload", 1.5f, ImVec2(0, 0), "");
                            silentId = ImGui::GetItemID();
                            {
                                ImVec2 rMin = ImGui::GetItemRectMin();
                                ImVec2 rMax = ImGui::GetItemRectMax();
                                silentCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        runSilentFrame(ImVec2(10.0f, 10.0f));
                        for (int f = 0; f < 60; ++f) {
                            runSilentFrame(silentCenter);
                            IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetActiveTooltipID() == 0);
                        }
                        const auto& stMap = ImGui::TimedTooltip::GetTooltipStateMap();
                        IMGEE_TEST_CHECK(stMap.find(silentId) == stMap.end() || !stMap.at(silentId).is_displayed);
                    }

                    // 3. CopyButton with explicit custom tooltip = "Copy visible log lines"
                    //    -> custom idle tip, then "**Copied!**..." flash tip after click
                    {
                        ImVec2 customCenter(0.0f, 0.0f);
                        ImGuiID customId = 0;
                        bool wasCopied = false;
                        auto runCustomFrame = [&](ImVec2 mPos, bool down) {
                            setTt154Mouse(mPos, down);
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(320.0f, 140.0f), ImGuiCond_Always);
                            ImGui::Begin("V154CopyCustomWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            (void)ImGui::CopyButtonEx("##v154_cb_custom", "log line 1\nlog line 2", 1.5f, ImVec2(0, 0), &wasCopied, "Copy visible log lines");
                            customId = ImGui::GetItemID();
                            {
                                ImVec2 rMin = ImGui::GetItemRectMin();
                                ImVec2 rMax = ImGui::GetItemRectMax();
                                customCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        runCustomFrame(ImVec2(10.0f, 10.0f), false);
                        for (int f = 0; f < 6; ++f) {
                            runCustomFrame(customCenter, false);
                        }
                        {
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(customId);
                            IMGEE_TEST_CHECK(st.is_displayed);
                            IMGEE_TEST_CHECK(st.last_text_hash == ImHashStr("Copy visible log lines"));
                        }

                        // Click to copy -> triggers is_recently_copied, dismisses active tip, then dwell shows "Copied!" flash tip
                        runCustomFrame(customCenter, true);
                        runCustomFrame(customCenter, false);
                        IMGEE_TEST_CHECK(wasCopied);
                        for (int f = 0; f < 6; ++f) {
                            runCustomFrame(customCenter, false);
                        }
                        {
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(customId);
                            IMGEE_TEST_CHECK(st.is_displayed);
                            IMGEE_TEST_CHECK(st.last_text_hash == ImHashStr("**Copied!**\n\nContents copied to clipboard."));
                        }
                        ImGui::TimedTooltip::ClearActiveTooltip();
                    }

                    // 4. Two regular TimedTooltip::TextMD calls on same item ID in same frame:
                    //    -> timers tick ONCE per frame, Begin never opens twice, text hash never thrashes
                    {
                        ImVec2 dupCenter(0.0f, 0.0f);
                        ImGuiID dupId = 0;
                        bool shownFirst  = false;
                        bool shownSecond = false;
                        auto runDupFrame = [&](ImVec2 mPos) {
                            setTt154Mouse(mPos, false);
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(320.0f, 140.0f), ImGuiCond_Always);
                            ImGui::Begin("V154DupTooltipWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            (void)ImGui::Button("DupTarget##v154");
                            dupId = ImGui::GetItemID();
                            {
                                ImVec2 rMin = ImGui::GetItemRectMin();
                                ImVec2 rMax = ImGui::GetItemRectMax();
                                dupCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            shownFirst  = ImGui::TimedTooltip::TextMD("Primary caller tip");
                            shownSecond = ImGui::TimedTooltip::TextMD("Accidental duplicate tip");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        runDupFrame(ImVec2(10.0f, 10.0f));
                        for (int f = 1; f <= 5; ++f) {
                            runDupFrame(dupCenter);
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(dupId);
                            IMGEE_TEST_CHECK(st.hover_cycles == f);
                            IMGEE_TEST_CHECK(!shownFirst);
                            IMGEE_TEST_CHECK(!shownSecond);
                        }
                        runDupFrame(dupCenter);
                        {
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(dupId);
                            IMGEE_TEST_CHECK(shownFirst);
                            IMGEE_TEST_CHECK(!shownSecond);
                            IMGEE_TEST_CHECK(st.hover_cycles == 6);
                            IMGEE_TEST_CHECK(st.display_cycles == 1);
                            IMGEE_TEST_CHECK(st.last_text_hash == ImHashStr("Primary caller tip"));
                        }
                        ImGui::TimedTooltip::ClearActiveTooltip();
                    }

                    // 5. Minimum-Floor Dwell Handoff (hover_delay_cycles == 6, hovered immediately):
                    //    -> default yields to trailing caller on every dwell frame and caller opens cleanly on frame 6!
                    {
                        tt154Cfg.hover_delay_cycles = 6;
                        ImVec2 f1Center(0.0f, 0.0f);
                        ImGuiID f1Id = 0;
                        bool f1CallerShown = false;
                        auto runF1Frame = [&](ImVec2 mPos, bool withCopy) {
                            setTt154Mouse(mPos, false);
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(320.0f, 140.0f), ImGuiCond_Always);
                            ImGui::Begin("V154Frame1HandoffWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            if (withCopy) {
                                (void)ImGui::CopyButton("##v154_f1_cb", "payload");
                                f1Id = ImGui::GetItemID();
                                f1CallerShown = ImGui::TimedTooltip::TextMD("Frame1 caller tip");
                            } else {
                                // Discover button center without touching ##v154_f1_cb tooltip state
                                ImVec2 p = ImGui::GetCursorScreenPos();
                                f1Center = ImVec2(p.x + 20.0f, p.y + 10.0f);
                            }
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        runF1Frame(ImVec2(10.0f, 10.0f), false);
                        for (int df = 0; df < 5; ++df) {
                            runF1Frame(f1Center, true);
                            IMGEE_TEST_CHECK(!f1CallerShown);
                        }
                        runF1Frame(f1Center, true);
                        {
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(f1Id);
                            IMGEE_TEST_CHECK(f1CallerShown);
                            IMGEE_TEST_CHECK(st.is_displayed);
                            IMGEE_TEST_CHECK(st.last_text_hash == ImHashStr("Frame1 caller tip"));
                        }
                        ImGui::TimedTooltip::ClearActiveTooltip();
                    }

                    setTt154Mouse(ImVec2(10.0f, 10.0f), false);
                    ImGui::TimedTooltip::SetDefaultTooltipConfig(nullptr);
                }

                // 7s. v1.5.5 Dynamic Cursors Switch, Knob Label Hover/Click-to-Toggle Tooltip & Demo Host-Theme Sync:
                {
                    bool v155PrevDown = false;
                    auto setV155Mouse = [&](ImVec2 p, bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        io.AddMousePosEvent(p.x, p.y);
                        if (down != v155PrevDown) {
                            io.AddMouseButtonEvent(0, down);
                            v155PrevDown = down;
                        }
#else
                        io.MousePos = p;
                        io.MouseDown[0] = down;
                        v155PrevDown = down;
#endif
                    };

                    // 1. ImGui::SetDynamicCursorsEnabled(false) suppresses Hand / ResizeEW cursor overrides
                    {
                        IMGEE_TEST_CHECK(ImGui::GetDynamicCursorsEnabled());
                        ImVec2 btnCenter(0.0f, 0.0f);
                        ImVec2 knobDialCenter(0.0f, 0.0f);
                        float v155CursorKnobVal = 0.5f;
                        ImGuiMouseCursor observedCursor = ImGuiMouseCursor_None;

                        auto runCursorFrame = [&](ImVec2 mPos, bool measure) {
                            setV155Mouse(mPos, false);
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(360.0f, 180.0f), ImGuiCond_Always);
                            ImGui::Begin("V155DynamicCursorWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            (void)ImGui::ButtonLink("CursorTarget##v155");
                            if (measure) {
                                ImVec2 rMin = ImGui::GetItemRectMin();
                                ImVec2 rMax = ImGui::GetItemRectMax();
                                btnCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImVec2 kStart = ImGui::GetCursorScreenPos();
                            (void)ImGui::Knob("Dial##v155_cur", &v155CursorKnobVal, 0.0f, 1.0f, "%.2f", 16.0f);
                            if (measure) {
                                knobDialCenter = ImVec2(kStart.x + 16.0f, kStart.y + 16.0f);
                            }
                            observedCursor = ImGui::GetMouseCursor();
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        runCursorFrame(ImVec2(4.0f, 4.0f), true);
                        // Enabled (default): ButtonLink -> Hand, Knob dial -> ResizeEW
                        ImGui::SetDynamicCursorsEnabled(true);
                        runCursorFrame(btnCenter, false);
                        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_Hand);
                        runCursorFrame(knobDialCenter, false);
                        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_ResizeEW);

                        // Disabled: both stay on Arrow
                        ImGui::SetDynamicCursorsEnabled(false);
                        IMGEE_TEST_CHECK(!ImGui::GetDynamicCursorsEnabled());
                        runCursorFrame(btnCenter, false);
                        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_Arrow);
                        runCursorFrame(knobDialCenter, false);
                        IMGEE_TEST_CHECK(observedCursor == ImGuiMouseCursor_Arrow);

                        // Restore enabled
                        ImGui::SetDynamicCursorsEnabled(true);
                        IMGEE_TEST_CHECK(ImGui::GetDynamicCursorsEnabled());
                    }

                    // 2. Knob & KnobWithReset label hover (Hand cursor) and click-to-toggle trailing TimedTooltip
                    {
                        ImGui::TimedTooltip::TooltipConfig v155TipCfg = ImGui::TimedTooltip::GetConfig();
                        v155TipCfg.hover_delay_cycles = 60; // High dwell so only click-toggle opens on frame 1
                        v155TipCfg.grace_period_cycles = 0;
                        ImGui::TimedTooltip::SetDefaultTooltipConfig(&v155TipCfg);
                        ImGui::TimedTooltip::ClearActiveTooltip();

                        float v155Knob1 = 0.50f;
                        float v155Knob2 = 0.72f;
                        ImVec2 k1LabelCenter(0.0f, 0.0f);
                        ImVec2 k1DialCenter(0.0f, 0.0f);
                        ImVec2 k2LabelCenter(0.0f, 0.0f);
                        ImGuiMouseCursor k1Cursor = ImGuiMouseCursor_None;
                        ImGuiMouseCursor k2Cursor = ImGuiMouseCursor_None;
                        bool k1TipShown = false;
                        bool k2TipShown = false;

                        auto runKnobLabelFrame = [&](ImVec2 mPos, bool down, bool measure) {
                            setV155Mouse(mPos, down);
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(480.0f, 220.0f), ImGuiCond_Always);
                            ImGui::Begin("V155KnobLabelTipWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            StackSnapshot v155KSnap = StackSnapshot::Capture();

                            const ImVec2 k1Pos = ImGui::GetCursorScreenPos();
                            (void)ImGui::Knob("Input Trim##v155_k1", &v155Knob1, 0.0f, 1.0f, "%.2f", 16.0f);
                            k1Cursor = ImGui::GetMouseCursor();
                            if (measure) {
                                ImVec2 rMin = ImGui::GetItemRectMin();
                                ImVec2 rMax = ImGui::GetItemRectMax();
                                k1DialCenter  = ImVec2(k1Pos.x + 16.0f, k1Pos.y + 16.0f);
                                k1LabelCenter = ImVec2(rMax.x - 20.0f, (rMin.y + rMax.y) * 0.5f);
                            }
                            k1TipShown = ImGui::TimedTooltip::TextMD("Standalone knob tooltip");

                            ImGui::Spacing();
                            (void)ImGui::KnobWithReset("Monitor Gain##v155_k2", &v155Knob2, 0.72f, 0.0f, 1.0f, "%.0f%%");
                            k2Cursor = ImGui::GetMouseCursor();
                            if (measure) {
                                ImVec2 rMin = ImGui::GetItemRectMin();
                                ImVec2 rMax = ImGui::GetItemRectMax();
                                k2LabelCenter = ImVec2(rMax.x - 24.0f, (rMin.y + rMax.y) * 0.5f);
                            }
                            k2TipShown = ImGui::TimedTooltip::TextMD("KnobWithReset tooltip");

                            v155KSnap.VerifyBalanced("V155KnobLabelTipWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        runKnobLabelFrame(ImVec2(4.0f, 4.0f), false, true);

                        // Standalone Knob: hover label -> Hand cursor; click label -> toggles tooltip ON then OFF
                        runKnobLabelFrame(k1LabelCenter, false, false);
                        IMGEE_TEST_CHECK(k1Cursor == ImGuiMouseCursor_Hand);
                        IMGEE_TEST_CHECK(!k1TipShown);

                        runKnobLabelFrame(k1LabelCenter, true, false);
                        IMGEE_TEST_CHECK(k1TipShown);
                        IMGEE_TEST_CHECK(std::fabs(v155Knob1 - 0.50f) < 0.001f);
                        runKnobLabelFrame(k1LabelCenter, false, false);
                        IMGEE_TEST_CHECK(k1TipShown);

                        // Second click on label dismisses tooltip
                        runKnobLabelFrame(k1LabelCenter, true, false);
                        IMGEE_TEST_CHECK(!k1TipShown);
                        runKnobLabelFrame(k1LabelCenter, false, false);
                        IMGEE_TEST_CHECK(!k1TipShown);

                        // Dial click suppresses tooltip (does NOT toggle it open)
                        runKnobLabelFrame(k1DialCenter, false, false);
                        IMGEE_TEST_CHECK(k1Cursor == ImGuiMouseCursor_ResizeEW);
                        runKnobLabelFrame(k1DialCenter, true, false);
                        IMGEE_TEST_CHECK(!k1TipShown);
                        runKnobLabelFrame(k1DialCenter, false, false);
                        IMGEE_TEST_CHECK(!k1TipShown);

                        // KnobWithReset: hover label -> Hand cursor; click label -> toggles tooltip ON then OFF
                        runKnobLabelFrame(k2LabelCenter, false, false);
                        IMGEE_TEST_CHECK(k2Cursor == ImGuiMouseCursor_Hand);
                        IMGEE_TEST_CHECK(!k2TipShown);

                        runKnobLabelFrame(k2LabelCenter, true, false);
                        IMGEE_TEST_CHECK(k2TipShown);
                        runKnobLabelFrame(k2LabelCenter, false, false);
                        IMGEE_TEST_CHECK(k2TipShown);

                        runKnobLabelFrame(k2LabelCenter, true, false);
                        IMGEE_TEST_CHECK(!k2TipShown);
                        runKnobLabelFrame(k2LabelCenter, false, false);
                        IMGEE_TEST_CHECK(!k2TipShown);

                        ImGui::TimedTooltip::SetDefaultTooltipConfig(nullptr);
                        ImGui::TimedTooltip::ClearActiveTooltip();
                        setV155Mouse(ImVec2(4.0f, 4.0f), false);
                    }

                    // 3. ShowImGeeDemoContent host-theme detection & RestoreHostStyle synchronization
                    {
                        const ImGuiStyle savedStyleBeforeV155 = ImGui::GetStyle();

                        // Case A: Host starts on ImGui Dark -> must detect theme_index == 2 (not 0)
                        ImGui::StyleColorsDark();
                        ImGuiID darkDemoId = 0;
                        {
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(900.0f, 640.0f), ImGuiCond_Always);
                            ImGui::Begin("V155DemoDarkSyncWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            darkDemoId = ImGui::GetID("##v155_dark_demo");
                            ImGui::ShowImGeeDemoContent("##v155_dark_demo");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }
                        {
                            auto& darkSt = ImGeeDemoDetail::GetOrCreateDemoState(darkDemoId);
                            IMGEE_TEST_CHECK(darkSt.theme_index == 2);
                            ImGeeDemoDetail::ApplyDemoTheme(darkSt, 0);
                            IMGEE_TEST_CHECK(darkSt.theme_index == 0);
                            ImGeeDemoDetail::RestoreHostStyle(darkSt);
                            IMGEE_TEST_CHECK(darkSt.theme_index == 2);
                        }

                        // Case B: Host starts on custom colors -> must detect theme_index == -1 ("Host Style")
                        ImGui::StyleColorsDark();
                        const ImVec4 customBg(0.11f, 0.27f, 0.19f, 1.0f);
                        ImGui::GetStyle().Colors[ImGuiCol_WindowBg] = customBg;
                        ImGuiID customDemoId = 0;
                        {
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(900.0f, 640.0f), ImGuiCond_Always);
                            ImGui::Begin("V155DemoCustomSyncWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            customDemoId = ImGui::GetID("##v155_custom_demo");
                            ImGui::ShowImGeeDemoContent("##v155_custom_demo");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }
                        {
                            auto& customSt = ImGeeDemoDetail::GetOrCreateDemoState(customDemoId);
                            IMGEE_TEST_CHECK(customSt.theme_index == -1);
                            ImGeeDemoDetail::ApplyDemoTheme(customSt, 4);
                            IMGEE_TEST_CHECK(customSt.theme_index == 4);
                            ImGeeDemoDetail::RestoreHostStyle(customSt);
                            IMGEE_TEST_CHECK(customSt.theme_index == -1);
                            IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].y - customBg.y) < 0.001f);
                        }

                        ImGui::GetStyle() = savedStyleBeforeV155;
                    }
                }

                // 7t. v1.5.5 Straight Keyboard-Style Vector Arrows (arrow-up/down/left/right) & Unicode Rescue:
                {
                    // Normalization, aliases, and distinct caret-* preservation:
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("arrow-up") == "arrow-up");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("arrow-down") == "arrow-down");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("arrow-left") == "arrow-left");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("arrow-right") == "arrow-right");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("up-arrow") == "arrow-up");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("down-arrow") == "arrow-down");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("left-arrow") == "arrow-left");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("right-arrow") == "arrow-right");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("\xE2\x86\x91") == "arrow-up");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("\xE2\x86\x93") == "arrow-down");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("\xE2\x86\x90") == "arrow-left");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("\xE2\x86\x92") == "arrow-right");
                    // Caret filled triangles remain distinct:
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("caret-up") == "caret-up");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("chevron-up") == "caret-up");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("triangle-up") == "caret-up");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("\xE2\x96\xB2") == "caret-up");

                    IMGEE_TEST_CHECK(ImGui::IsVectorIcon("arrow-up"));
                    IMGEE_TEST_CHECK(ImGui::IsVectorIcon("arrow-down"));
                    IMGEE_TEST_CHECK(ImGui::IsVectorIcon("arrow-left"));
                    IMGEE_TEST_CHECK(ImGui::IsVectorIcon("arrow-right"));
                    IMGEE_TEST_CHECK(ImGui::IsVectorIcon("up-arrow"));
                    IMGEE_TEST_CHECK(ImGui::IsVectorIcon("\xE2\x86\x91"));

                    // Markdown PreprocessMarkdownIconsAndShortcodes: raw Unicode, backtick rescue, shortcodes
                    {
                        const std::string rawMd = "Alt+\xE2\x86\x91 `\xE2\x86\x93` :arrow-left: \xE2\x86\x92";
                        std::string rescuedMd;
                        IMGEE_TEST_CHECK(ImGui::PreprocessMarkdownIconsAndShortcodes(rawMd.c_str(), rawMd.size(), rescuedMd));
                        IMGEE_TEST_CHECK(rescuedMd.find("<icon arrow-up />") != std::string::npos);
                        IMGEE_TEST_CHECK(rescuedMd.find("<icon arrow-down />") != std::string::npos);
                        IMGEE_TEST_CHECK(rescuedMd.find("<icon arrow-left />") != std::string::npos);
                        IMGEE_TEST_CHECK(rescuedMd.find("<icon arrow-right />") != std::string::npos);
                    }

                    // Live rendering: DrawVectorIcon, ImGui::Kbd("↑"), Markdown <kbd>Alt</kbd>+<kbd>↑</kbd>, and StyledText:
                    {
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(480.0f, 220.0f), ImGuiCond_Always);
                        ImGui::Begin("V155ArrowIconsWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot v155ArrSnap = StackSnapshot::Capture();
                        ImDrawList* v155ArrDl = ImGui::GetWindowDrawList();

                        const char* const arrNames[4] = { "arrow-up", "arrow-down", "arrow-left", "arrow-right" };
                        for (int ai = 0; ai < 4; ++ai) {
                            const int vBefore = v155ArrDl->VtxBuffer.Size;
                            IMGEE_TEST_CHECK(ImGui::DrawVectorIcon(v155ArrDl, ImVec2(40.0f + ai * 24.0f, 50.0f), 18.0f, IM_COL32_WHITE, arrNames[ai]));
                            IMGEE_TEST_CHECK(v155ArrDl->VtxBuffer.Size > vBefore);
                        }

                        // ImGui::Kbd("↑") emits vector arrow geometry inside the keycap
                        const int vKbdPlainBefore = v155ArrDl->VtxBuffer.Size;
                        ImGui::Kbd("X");
                        const int vKbdPlainDelta = v155ArrDl->VtxBuffer.Size - vKbdPlainBefore;
                        ImGui::SameLine();
                        const int vKbdArrBefore = v155ArrDl->VtxBuffer.Size;
                        ImGui::Kbd("\xE2\x86\x91");
                        const int vKbdArrDelta = v155ArrDl->VtxBuffer.Size - vKbdArrBefore;
                        IMGEE_TEST_CHECK(vKbdArrDelta > vKbdPlainDelta); // Vector shaft + V-chevron adds >1 quad vs single glyph

                        // Markdown & StyledText arrow rescue
                        const int vMdArrBefore = v155ArrDl->VtxBuffer.Size;
                        ImGui::MD::Text("<kbd>Alt</kbd>+<kbd>\xE2\x86\x91</kbd> Alt+\xE2\x86\x93 :arrow-right:");
                        IMGEE_TEST_CHECK(v155ArrDl->VtxBuffer.Size > vMdArrBefore);

                        const int vStArrBefore = v155ArrDl->VtxBuffer.Size;
                        ImGui::StyledText("Step \xE2\x86\x90 \xE2\x86\x91 \xE2\x86\x92 \xE2\x86\x93 <kbd>\xE2\x86\x91</kbd>");
                        IMGEE_TEST_CHECK(v155ArrDl->VtxBuffer.Size > vStArrBefore);

                        v155ArrSnap.VerifyBalanced("V155ArrowIconsWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }
                }

                // 7u. v1.5.5 Round-2 Fixes: TimedTooltip::GetActiveFontScale (16px + global scale + 2x damped curve),
                //     macOS-safe io.KeyAlt fine modifier (SliderWithReset & Knob), and live Demo Glass HUD opacity:
                {
                    // 1. TimedTooltip::GetActiveFontScale() with 16px base font:
                    //    - 1.0x local zoom -> == 1.0f (no /14.0f inflation)
                    //    - 1.5x global scale -> == 1.0f (no double-counting global_font_scale)
                    //    - 2.0x local SetWindowFontScale(2.0f) -> == 1.55f (v2.4 damped curve)
                    {
                        ImGui::TimedTooltip::TooltipConfig dampedCfg;
                        dampedCfg.font_scale_policy = ImGui::TimedTooltip::TooltipFontScale_Damped;
                        dampedCfg.font_scale_multiplier = 1.0f;
                        dampedCfg.font_scale = 0.0f;

                        // 1a. 16px font at 1.0x local zoom
                        ImGui::NewFrame();
                        ImGui::Begin("V155FontScaleWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        ImGui::ImGeeCompat::PushFont(atlasFonts.regular16);
                        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
                        const float s16_1x = ImGui::TimedTooltip::GetActiveFontScale(&dampedCfg);
                        IMGEE_TEST_CHECK(std::fabs(s16_1x - 1.0f) < 0.001f);

                        // 1b. 16px font at 2.0x local zoom -> 1.0 + (2.0 - 1.0) * 0.55 = 1.55f
                        ImGui::ImGeeCompat::SetWindowFontScale(2.0f);
                        const float s16_2x = ImGui::TimedTooltip::GetActiveFontScale(&dampedCfg);
                        IMGEE_TEST_CHECK(std::fabs(s16_2x - 1.55f) < 0.001f);
                        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
                        ImGui::PopFont();
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();

                        // 1c. 16px font at 1.5x global scale -> STILL 1.0f (zero double-counting!)
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                        const float savedGlobalScale = ImGui::GetStyle().FontScaleMain;
                        ImGui::GetStyle().FontScaleMain = 1.5f;
#else
                        const float savedGlobalScale = io.FontGlobalScale;
                        io.FontGlobalScale = 1.5f;
#endif
                        ImGui::NewFrame();
                        ImGui::Begin("V155FontScaleGlobalWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        ImGui::ImGeeCompat::PushFont(atlasFonts.regular16);
                        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
                        const float s16_global15 = ImGui::TimedTooltip::GetActiveFontScale(&dampedCfg);
                        IMGEE_TEST_CHECK(std::fabs(s16_global15 - 1.0f) < 0.001f);
                        ImGui::PopFont();
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                        ImGui::GetStyle().FontScaleMain = savedGlobalScale;
#else
                        io.FontGlobalScale = savedGlobalScale;
#endif
                    }

                    // 2. macOS-safe io.KeyAlt fine precision modifier (0.25x) for WheelStepModifier & Knob:
                    {
                        ImGuiIO modIo;
                        modIo.KeyShift = false; modIo.KeyAlt = false; modIo.KeyCtrl = false; modIo.KeySuper = false;
                        IMGEE_TEST_CHECK(std::fabs(ImGui::WheelSliderDetail::WheelStepModifier(modIo) - 1.0f) < 0.001f);
                        modIo.KeyAlt = true;
                        IMGEE_TEST_CHECK(std::fabs(ImGui::WheelSliderDetail::WheelStepModifier(modIo) - 0.25f) < 0.001f);
                        modIo.KeyAlt = false; modIo.KeySuper = true;
                        IMGEE_TEST_CHECK(std::fabs(ImGui::WheelSliderDetail::WheelStepModifier(modIo) - 4.0f) < 0.001f);

                        // Live Knob wheel tick with KeyAlt held -> 0.25x wheel_step
                        float altKnobVal = 0.50f;
                        ImVec2 altKnobDial(0.0f, 0.0f);
                        auto runAltKnobFrame = [&](ImVec2 mPos, float wheelDelta, bool altHeld, bool measure) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                            io.AddMousePosEvent(mPos.x, mPos.y);
                            if (wheelDelta != 0.0f) io.AddMouseWheelEvent(0.0f, wheelDelta);
                            io.AddKeyEvent(ImGuiMod_Alt, altHeld);
#else
                            io.MousePos = mPos;
                            io.MouseWheel = wheelDelta;
                            io.KeyAlt = altHeld;
#endif
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(320.0f, 160.0f), ImGuiCond_Always);
                            ImGui::Begin("V155AltKnobWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            ImVec2 kp = ImGui::GetCursorScreenPos();
                            (void)ImGui::Knob("AltDial##v155_alt", &altKnobVal, 0.0f, 1.0f, "%.3f", 18.0f, 0.04f);
                            if (measure) altKnobDial = ImVec2(kp.x + 18.0f, kp.y + 18.0f);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        runAltKnobFrame(ImVec2(4.0f, 4.0f), 0.0f, false, true);
                        runAltKnobFrame(altKnobDial, 0.0f, false, false);
                        runAltKnobFrame(altKnobDial, 1.0f, true, false); // +0.04 * 0.25 = +0.01
                        IMGEE_TEST_CHECK(std::fabs(altKnobVal - 0.51f) < 0.0015f);
                        runAltKnobFrame(ImVec2(4.0f, 4.0f), 0.0f, false, false);
                    }

                    // 3. Live Demo Glass / Transparent HUD backdrop alpha & RestoreHostStyle:
                    {
                        const ImGuiStyle savedStyleV155u = ImGui::GetStyle();
                        ImGui::StyleColorsDark();
                        const float origAlpha = ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w;
                        ImGuiID glassDemoId = 0;
                        {
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(900.0f, 640.0f), ImGuiCond_Always);
                            ImGui::Begin("V155DemoGlassWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            glassDemoId = ImGui::GetID("##v155_glass_demo");
                            ImGui::ShowImGeeDemoContent("##v155_glass_demo");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }
                        auto& gSt = ImGeeDemoDetail::GetOrCreateDemoState(glassDemoId);
                        gSt.slider_opacity = 0.45f;
                        gSt.toggle_hud = true;
                        gSt.ApplyGlassOpacityToStyle();
                        IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w - 0.45f) < 0.001f);
                        ImGeeDemoDetail::RestoreHostStyle(gSt);
                        IMGEE_TEST_CHECK(!gSt.toggle_hud);
                        IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w - origAlpha) < 0.001f);
                        ImGui::GetStyle() = savedStyleV155u;
                    }
                }

                // 7v. v1.5.5 Hermetic TimedTooltip Table Color Isolation & Line-Contained Badge/Pill/Kbd Bounds:
                {
                    // 1. Inside a yellow sticky-note TimedTooltip hosted on Charcoal (dark TableHeaderBg),
                    //    ImGuiCol_TableHeaderBg must have high luminance contrast against ImGuiCol_Text
                    //    and StackSnapshot must remain perfectly balanced:
                    {
                        const ImGuiStyle savedStyleV155v = ImGui::GetStyle();
                        ImGui::StyleColorsCharcoal();
                        ImGui::TimedTooltip::TooltipConfig isoCfg; // default light yellow sticky-note
                        isoCfg.hover_delay_cycles = 6;
                        isoCfg.grace_period_cycles = 0;
                        ImGui::TimedTooltip::ClearActiveTooltip();

                        bool isoOpened = false;
                        float headerLum = 0.0f;
                        float textLum   = 0.0f;
                        for (int f = 0; f < 8 && !isoOpened; ++f) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(420.0f, 180.0f), ImGuiCond_Always);
                            ImGui::Begin("V155TooltipIsoWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            StackSnapshot isoSnap = StackSnapshot::Capture();
                            const ImGuiID isoId = ImGui::GetID("##v155_iso_tip");
                            if (ImGui::TimedTooltip::BeginStationaryTooltipProxy(isoId, true, &isoCfg)) {
                                isoOpened = true;
                                const ImVec4 txtC = ImGui::GetStyleColorVec4(ImGuiCol_Text);
                                textLum = txtC.x * 0.299f + txtC.y * 0.587f + txtC.z * 0.114f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18000)
                                const ImVec4 hdrC = ImGui::GetStyleColorVec4(ImGuiCol_TableHeaderBg);
                                headerLum = hdrC.x * 0.299f + hdrC.y * 0.587f + hdrC.z * 0.114f;
#else
                                headerLum = 0.85f;
#endif
                                ImGui::TextUnformatted("Table header contrast check");
                                ImGui::TimedTooltip::EndStationaryTooltip(isoId);
                            }
                            isoSnap.VerifyBalanced("V155TooltipIsoWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }
                        IMGEE_TEST_CHECK(isoOpened);
                        IMGEE_TEST_CHECK(headerLum > 0.70f);
                        IMGEE_TEST_CHECK((headerLum - textLum) > 0.55f);
                        ImGui::TimedTooltip::ClearActiveTooltip();
                        ImGui::GetStyle() = savedStyleV155v;
                    }

                    // 2. Compact, line-contained vertical bounds for Badge, Pill, PillNamed, and Kbd:
                    //    Every outer capsule height must stay <= GetFontSize() + 0.5f:
                    {
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(480.0f, 220.0f), ImGuiCond_Always);
                        ImGui::Begin("V155CapsuleBoundsWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot capSnap = StackSnapshot::Capture();

                        ImFont* testFonts[2] = { atlasFonts.regular16, atlasFonts.baseline14 };
                        for (int fi = 0; fi < 2; ++fi) {
                            ImGui::ImGeeCompat::PushFont(testFonts[fi]);
                            const float fs = ImGui::GetFontSize();

                            ImGui::Badge("SUCCESS", ImGui::ImGuiBadgeVariant_Success);
                            IMGEE_TEST_CHECK((ImGui::GetItemRectMax().y - ImGui::GetItemRectMin().y) <= fs + 0.5f);

                            ImGui::SameLine();
                            ImGui::Pill("v" IMGEE_VERSION, ImGui::ImGuiBadgeVariant_Primary);
                            IMGEE_TEST_CHECK((ImGui::GetItemRectMax().y - ImGui::GetItemRectMin().y) <= fs + 0.5f);

                            ImGui::SameLine();
                            ImGui::PillNamed("check", "SYNCED", ImVec4(0.15f, 0.68f, 0.35f, 1.0f));
                            IMGEE_TEST_CHECK((ImGui::GetItemRectMax().y - ImGui::GetItemRectMin().y) <= fs + 0.5f);

                            ImGui::SameLine();
                            ImGui::Kbd("Ctrl+F");
                            IMGEE_TEST_CHECK((ImGui::GetItemRectMax().y - ImGui::GetItemRectMin().y) <= fs + 0.5f);

                            ImGui::SameLine();
                            ImGui::Kbd("\xE2\x86\x91");
                            IMGEE_TEST_CHECK((ImGui::GetItemRectMax().y - ImGui::GetItemRectMin().y) <= fs + 0.5f);

                            ImGui::PopFont();
                        }

                        capSnap.VerifyBalanced("V155CapsuleBoundsWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }
                }

                // 7w. v1.5.5 Round-3 Fixes: Bold+Inline-Code '*' Shielding, Multi-Char Inline-Code
                //     Unicode Rescue, StyledText <key>/<kbd>/<kdb>/<keycap> Proportional Parity &
                //     CopyLastItemButton fallback_text Overload:
                {
                    // 1. Markdown emphasis + inline code precedence: **Zero-Inert-Arrow `*Link` Wrappers**
                    {
                        struct EmCapture {
                            int boldOpen  = 0;
                            int boldClose = 0;
                            int codeOpen  = 0;
                            int codeClose = 0;
                        } emCap;

                        ImGui::MarkdownConfig emCfg;
                        emCfg.userData = &emCap;
                        emCfg.formatCallback = [](const ImGui::MarkdownFormatInfo& info, bool start) {
                            EmCapture* cap = static_cast<EmCapture*>(info.config ? info.config->userData : nullptr);
                            if (!cap || info.type != ImGui::MarkdownFormatType::EMPHASIS) return;
                            if (info.emphasisChar == '*' && info.level == 2) {
                                if (start) cap->boldOpen++; else cap->boldClose++;
                            } else if (info.emphasisChar == '`') {
                                if (start) cap->codeOpen++; else cap->codeClose++;
                            }
                        };

                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(520.0f, 180.0f), ImGuiCond_Always);
                        ImGui::Begin("V155BoldCodeShieldWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot bcSnap = StackSnapshot::Capture();
                        const char* sample1 = "**Zero-Inert-Arrow `*Link` Wrappers**";
                        ImGui::MarkdownExt(sample1, std::strlen(sample1), &emCfg, true);
                        IMGEE_TEST_CHECK(emCap.boldOpen == 2 && emCap.boldClose == 2);
                        IMGEE_TEST_CHECK(emCap.codeOpen == 1 && emCap.codeClose == 1);

                        // Also test inline code immediately inside bold: **`*Link`**
                        emCap = EmCapture{};
                        const char* sample2 = "**`*Link`**";
                        ImGui::MarkdownExt(sample2, std::strlen(sample2), &emCfg, true);
                        IMGEE_TEST_CHECK(emCap.boldOpen == emCap.boldClose);
                        IMGEE_TEST_CHECK(emCap.codeOpen == 1 && emCap.codeClose == 1);

                        bcSnap.VerifyBalanced("V155BoldCodeShieldWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    }

                    // 2. Multi-character inline code Unicode rescue: `ImGui::Key("↑")`
                    {
                        const std::string multiCode = "`ImGui::Key(\"\xE2\x86\x91\")`";
                        std::string rescuedMulti;
                        IMGEE_TEST_CHECK(ImGui::PreprocessMarkdownIconsAndShortcodes(multiCode.c_str(), multiCode.size(), rescuedMulti));
                        IMGEE_TEST_CHECK(rescuedMulti == "`ImGui::Key(\"`<icon arrow-up />`\")`");

                        // Pure ASCII shortcode inside inline code must remain untouched verbatim:
                        const std::string asciiCode = "`ImGui::Key(\":arrow-up:\")`";
                        std::string rescuedAscii;
                        IMGEE_TEST_CHECK(!ImGui::PreprocessMarkdownIconsAndShortcodes(asciiCode.c_str(), asciiCode.size(), rescuedAscii));
                    }

                    // 3. StyledText <key>/<kbd>/<kdb>/<keycap> proportional font parity + Key("↑") symmetry:
                    {
                        ImGui::SetFontRole(ImGui::ImFontRole::Regular, atlasFonts.regular16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Monospace, atlasFonts.compact12);

                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(520.0f, 220.0f), ImGuiCond_Always);
                        ImGui::Begin("V155KeyParityWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot kpSnap = StackSnapshot::Capture();
                        ImGui::ImGeeCompat::PushFont(atlasFonts.regular16);
                        const float fs16 = ImGui::GetFontSize();

                        ImGui::Key("Ctrl+F");
                        const float directKeyW = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;

                        const char* const keyTags[4] = {
                            "<key>Ctrl+F</key>",
                            "<kbd>Ctrl+F</kbd>",
                            "<kdb>Ctrl+F</kdb>",
                            "<keycap>Ctrl+F</keycap>"
                        };
                        for (int ti = 0; ti < 4; ++ti) {
                            ImGui::StyledTextUnformatted(keyTags[ti]);
                            const float stKeyW = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
                            IMGEE_TEST_CHECK(std::fabs(stKeyW - directKeyW) < 0.5f);
                        }

                        // Straight arrow keycap horizontal symmetry & optical bounds
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 0.37f); // Fractional cursor test
                        ImGui::Key("\xE2\x86\x91");
                        const ImVec2 arrMin = ImGui::GetItemRectMin();
                        const ImVec2 arrMax = ImGui::GetItemRectMax();
                        const float arrW = arrMax.x - arrMin.x;
                        const float arrH = arrMax.y - arrMin.y;
                        IMGEE_TEST_CHECK(std::fabs(arrMin.x - std::floor(arrMin.x)) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(arrW - std::round(arrW)) < 0.001f);
                        IMGEE_TEST_CHECK(arrH <= fs16 + 0.5f);

                        ImGui::PopFont();
                        kpSnap.VerifyBalanced("V155KeyParityWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                        ImGui::ClearFontRoles();
                    }

                    // 4. CopyLastItemButton fallback_text overload works unconditionally when InputText is unfocused:
                    {
                        char unfocusBuf[64] = "KSFO DCT KLAX";
                        ImVec2 cbCenter(0.0f, 0.0f);
                        bool cbFired = false;
                        bool prevDown = false;
                        auto runCbFrame = [&](ImVec2 mPos, bool down, bool measure) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                            io.AddMousePosEvent(mPos.x, mPos.y);
                            if (down != prevDown) { io.AddMouseButtonEvent(0, down); prevDown = down; }
#else
                            io.MousePos = mPos; io.MouseDown[0] = down; prevDown = down;
#endif
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(420.0f, 140.0f), ImGuiCond_Always);
                            ImGui::Begin("V155CopyFallbackWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            ImGui::SetNextItemWidth(180.0f);
                            ImGui::InputText("##v155w_in", unfocusBuf, sizeof(unfocusBuf));
                            ImGui::SameLine();
                            if (ImGui::CopyLastItemButton("##v155w_cb", unfocusBuf)) {
                                cbFired = true;
                            }
                            if (measure) {
                                ImVec2 rMin = ImGui::GetItemRectMin();
                                ImVec2 rMax = ImGui::GetItemRectMax();
                                cbCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        ImGui::SetClipboardText("");
                        runCbFrame(ImVec2(4.0f, 4.0f), false, true);
                        runCbFrame(cbCenter, false, false);
                        runCbFrame(cbCenter, true, false);
                        runCbFrame(cbCenter, false, false);
                        IMGEE_TEST_CHECK(cbFired);
                        IMGEE_TEST_CHECK(std::strcmp(ImGui::GetClipboardText(), "KSFO DCT KLAX") == 0);
                        runCbFrame(ImVec2(4.0f, 4.0f), false, false);
                    }
                }

                // 7x. v1.5.5 ABC Opaque Neutral Backdrop + Saturation / Opacity Model in ShowImGeeDemoContent:
                {
                    const ImGuiStyle savedStyleV155x = ImGui::GetStyle();
                    ImGui::StyleColorsCharcoal();
                    ImGuiID xDemoId = 0;

                    auto runDemoBackdropFrame = [&](bool hostTransparent, int tabIdx, int& outBgVtxDelta) {
                        ImGui::SetImGeeDemoTab(tabIdx);
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(24.0f, 24.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(920.0f, 640.0f), ImGuiCond_Always);
                        ImGui::Begin("V155xBackdropWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot xSnap = StackSnapshot::Capture();
                        xDemoId = ImGui::GetID("##v155x_backdrop_demo");
                        const int bgBefore = ImGui::GetBackgroundDrawList()->VtxBuffer.Size;
                        ImGui::ShowImGeeDemoContent("##v155x_backdrop_demo", hostTransparent);
                        const int bgAfter = ImGui::GetBackgroundDrawList()->VtxBuffer.Size;
                        outBgVtxDelta = bgAfter - bgBefore;
                        xSnap.VerifyBalanced("V155xBackdropWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    };

                    // 1. Default state (Glass OFF, host transparent): opaque neutral backdrop is drawn
                    int bgDeltaOpaque = 0;
                    runDemoBackdropFrame(true, 0, bgDeltaOpaque);
                    IMGEE_TEST_CHECK(bgDeltaOpaque > 0);

                    auto& xSt = ImGeeDemoDetail::GetOrCreateDemoState(xDemoId);
                    xSt.slider_opacity = 0.42f;
                    xSt.ApplyGlassOpacityToStyle();
                    IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w - 0.42f) < 0.001f);

                    // 2. Glass ON on transparent host (Tab 2): no neutral backdrop drawn; slider_opacity preserved
                    xSt.toggle_hud = true;
                    xSt.ApplyGlassOpacityToStyle();
                    int bgDeltaGlass = 0;
                    runDemoBackdropFrame(true, 1, bgDeltaGlass);
                    IMGEE_TEST_CHECK(bgDeltaGlass == 0);
                    IMGEE_TEST_CHECK(std::fabs(xSt.slider_opacity - 0.42f) < 0.0001f);
                    IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w - 0.42f) < 0.001f);

                    // 3. Popped out to opaque OS window (host_supports_transparency = false) while Glass preference stays ON:
                    //    opaque neutral backdrop MUST be drawn, and both slider_opacity & toggle_hud remain intact
                    int bgDeltaPopout = 0;
                    runDemoBackdropFrame(false, 1, bgDeltaPopout);
                    IMGEE_TEST_CHECK(bgDeltaPopout > 0);
                    IMGEE_TEST_CHECK(xSt.toggle_hud == true);
                    IMGEE_TEST_CHECK(std::fabs(xSt.slider_opacity - 0.42f) < 0.0001f);
                    IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w - 0.42f) < 0.001f);

                    // 4. Light theme (Paper Light) opaque backdrop + pop back into transparent host
                    ImGeeDemoDetail::ApplyDemoTheme(xSt, 4);
                    int bgDeltaLightOpaque = 0;
                    runDemoBackdropFrame(false, 0, bgDeltaLightOpaque);
                    IMGEE_TEST_CHECK(bgDeltaLightOpaque > 0);
                    IMGEE_TEST_CHECK(std::fabs(xSt.slider_opacity - 0.42f) < 0.0001f);

                    int bgDeltaReturnGlass = 0;
                    runDemoBackdropFrame(true, 0, bgDeltaReturnGlass);
                    IMGEE_TEST_CHECK(bgDeltaReturnGlass == 0);
                    IMGEE_TEST_CHECK(std::fabs(xSt.slider_opacity - 0.42f) < 0.0001f);

                    // 5. Glass OFF on transparent host: neutral backdrop returns and slider_opacity stays 0.42f
                    xSt.toggle_hud = false;
                    xSt.ApplyGlassOpacityToStyle();
                    int bgDeltaOffAgain = 0;
                    runDemoBackdropFrame(true, 1, bgDeltaOffAgain);
                    IMGEE_TEST_CHECK(bgDeltaOffAgain > 0);
                    IMGEE_TEST_CHECK(std::fabs(xSt.slider_opacity - 0.42f) < 0.0001f);
                    IMGEE_TEST_CHECK(std::fabs(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w - 0.42f) < 0.001f);

                    ImGui::GetStyle() = savedStyleV155x;
                }

                // 7y. v1.5.5 Exhaustive Theme Invariance Across Starting Themes (0 .. ImGuiCol_COUNT - 1):
                //     Regression guard for Peter Buckner's Light -> Charcoal color-leakage report.
                {
                    using ThemeFn = void (*)(ImGuiStyle*);
                    const ThemeFn kThemes[3] = {
                        &ImGui::StyleColorsCharcoal,
                        &ImGui::StyleColorsRusty,
                        &ImGui::StyleColorsPaperLight
                    };
                    for (int t = 0; t < 3; ++t) {
                        ImGuiStyle fromLight;
                        ImGuiStyle fromDark;
                        ImGuiStyle fromClassic;
                        ImGui::StyleColorsLight(&fromLight);
                        ImGui::StyleColorsDark(&fromDark);
                        ImGui::StyleColorsClassic(&fromClassic);

                        kThemes[t](&fromLight);
                        kThemes[t](&fromDark);
                        kThemes[t](&fromClassic);

                        for (int c = 0; c < ImGuiCol_COUNT; ++c) {
                            IMGEE_TEST_CHECK(std::memcmp(&fromLight.Colors[c], &fromDark.Colors[c], sizeof(ImVec4)) == 0);
                            IMGEE_TEST_CHECK(std::memcmp(&fromLight.Colors[c], &fromClassic.Colors[c], sizeof(ImVec4)) == 0);
                        }

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                        // Verify InputTextCursor matches theme text (never leaks dark caret onto dark theme)
                        IMGEE_TEST_CHECK(std::memcmp(&fromLight.Colors[ImGuiCol_InputTextCursor],
                                                     &fromLight.Colors[ImGuiCol_Text], sizeof(ImVec4)) == 0);
#endif
                        if (t == 0 || t == 1) {
                            // Dark themes: crisp high-luminance text & cursor
                            const ImVec4& txt = fromLight.Colors[ImGuiCol_Text];
                            IMGEE_TEST_CHECK((0.299f * txt.x + 0.587f * txt.y + 0.114f * txt.z) > 0.85f);
                        } else {
                            // Paper Light: crisp dark ink text & cursor
                            const ImVec4& txt = fromLight.Colors[ImGuiCol_Text];
                            IMGEE_TEST_CHECK((0.299f * txt.x + 0.587f * txt.y + 0.114f * txt.z) < 0.25f);
                        }
                    }
                }

                // 7z. v1.5.6 Regression Suite (Dwell Floor, Adaptive Timeout, DocViewer Ctrl+F Opt-In,
                //     Glass OFF->ON Clamp, and BeginMenuStrip Wheel Navigation):
                {
                    // 1. TimedTooltip hover_delay_cycles == 0 MUST NEVER fire while unhovered,
                    //    and MUST defensively clamp to 6 frames when hovered:
                    {
                        ImGui::TimedTooltip::TooltipConfig zeroCfg = ImGui::TimedTooltip::GetConfig();
                        zeroCfg.hover_delay_cycles = 0;
                        zeroCfg.grace_period_cycles = 0;
                        ImGui::TimedTooltip::ClearActiveTooltip();

                        const ImGuiID unhovId = 0x77156001u;
                        const ImGuiID hovId   = 0x77156002u;
                        for (int f = 0; f < 10; ++f) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(320.0f, 120.0f), ImGuiCond_Always);
                            ImGui::Begin("V156ZeroDwellWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            const bool firedUnhovered = ImGui::TimedTooltip::TextProxy(unhovId, false, &zeroCfg, "Must never fire unhovered");
                            IMGEE_TEST_CHECK(!firedUnhovered);
                            const bool firedHovered = ImGui::TimedTooltip::TextProxy(hovId, true, &zeroCfg, "Clamps to 6-frame dwell floor");
                            if (f < 5) {
                                IMGEE_TEST_CHECK(!firedHovered);
                            } else {
                                IMGEE_TEST_CHECK(firedHovered);
                            }
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }
                        ImGui::TimedTooltip::ClearActiveTooltip();
                    }

                    // 2. TimedTooltip adaptive short-vs-long max_display_cycles inner height calculation:
                    {
                        const int base = 504;
                        const float lineH = 18.0f;
                        const float scale = 1.0f;
                        const float skew  = 0.5f;
                        const int t1Line = ImGui::TimedTooltip::Detail::ComputeAdaptiveMaxTimeout(base, 180.0f, 16.0f, lineH, scale, skew);
                        const int t2Line = ImGui::TimedTooltip::Detail::ComputeAdaptiveMaxTimeout(base, 240.0f, 36.0f, lineH, scale, skew);
                        const int t3Line = ImGui::TimedTooltip::Detail::ComputeAdaptiveMaxTimeout(base, 300.0f, 64.0f, lineH, scale, skew);
                        const int tTall  = ImGui::TimedTooltip::Detail::ComputeAdaptiveMaxTimeout(base, 360.0f, 220.0f, lineH, scale, skew);
                        IMGEE_TEST_CHECK(t1Line < base);
                        IMGEE_TEST_CHECK(t2Line < base);
                        IMGEE_TEST_CHECK(t1Line <= t2Line);
                        IMGEE_TEST_CHECK(t3Line == base);
                        IMGEE_TEST_CHECK(tTall > base);
                    }

                    // 3. DocumentViewerConfig::enableSearchShortcut defaults to false (does NOT intercept Ctrl+F)
                    //    and opens Find when explicitly opted in (enableSearchShortcut = true):
                    {
                        ImGui::DocumentViewerConfig defDvCfg;
                        IMGEE_TEST_CHECK(defDvCfg.enableSearchShortcut == false);

                        auto runDvShortcutFrame = [&](ImGui::DocumentViewerConfig& cfg, ImGui::DocumentViewerState& st, bool sendCtrlF) {
                            io.DeltaTime = 1.0f / 60.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                            if (sendCtrlF) {
                                io.AddKeyEvent(ImGuiMod_Ctrl, true);
                                io.AddKeyEvent(ImGuiKey_F, true);
                            } else {
                                io.AddKeyEvent(ImGuiKey_F, false);
                                io.AddKeyEvent(ImGuiMod_Ctrl, false);
                            }
#else
                            io.KeyCtrl = sendCtrlF;
                            io.KeysDown[static_cast<int>('F')] = sendCtrlF;
#endif
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(560.0f, 260.0f), ImGuiCond_Always);
                            ImGui::Begin("V156DvShortcutWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            (void)ImGui::DocumentViewer("##v156_dv_sc", "# Sample\n\nBody text.", st, &cfg);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        ImGui::DocumentViewerState stOff;
                        runDvShortcutFrame(defDvCfg, stOff, false);
                        runDvShortcutFrame(defDvCfg, stOff, true);
                        runDvShortcutFrame(defDvCfg, stOff, false);
                        IMGEE_TEST_CHECK(stOff.search_open == false);

                        ImGui::DocumentViewerConfig optInDvCfg;
                        optInDvCfg.enableSearchShortcut = true;
                        ImGui::DocumentViewerState stOn;
                        runDvShortcutFrame(optInDvCfg, stOn, false);
                        runDvShortcutFrame(optInDvCfg, stOn, true);
                        runDvShortcutFrame(optInDvCfg, stOn, false);
                        IMGEE_TEST_CHECK(stOn.search_open == true);
                    }

                    // 4. Glass OFF -> ON opacity clamp [0.85, 0.95] & ON -> OFF preservation:
                    {
                        const ImGuiStyle savedStyleV156 = ImGui::GetStyle();
                        ImGeeDemoDetail::ImGeeDemoState gState;
                        gState.slider_opacity = 0.40f;
                        gState.toggle_hud = true;
                        gState.OnGlassToggled(false, true);
                        IMGEE_TEST_CHECK(std::fabs(gState.slider_opacity - 0.85f) < 0.0001f);

                        gState.slider_opacity = 1.00f;
                        gState.toggle_hud = true;
                        gState.OnGlassToggled(false, true);
                        IMGEE_TEST_CHECK(std::fabs(gState.slider_opacity - 0.95f) < 0.0001f);

                        gState.slider_opacity = 0.62f;
                        gState.toggle_hud = false;
                        gState.OnGlassToggled(true, true);
                        IMGEE_TEST_CHECK(std::fabs(gState.slider_opacity - 0.62f) < 0.0001f);
                        ImGui::GetStyle() = savedStyleV156;
                    }

                    // 5. BeginMenuStrip / BeginStripMenu + MenuItemLink wheel navigation (step + latch + Enter activate):
                    {
                        ImGui::MenuStripState stripSt;
                        ImGui::MenuStripConfig stripCfg;
                        stripCfg.anchor = ImGuiPopupAnchor_BelowItem;
                        stripCfg.align  = ImGuiPopupAlign_Left;

                        ImVec2 triggerCenter(0.0f, 0.0f);
                        ImVec2 popupCenter(0.0f, 0.0f);
                        int firedIdx = -1;
                        int totalFires = 0;
                        bool prevDown = false;

                        auto runStripWheelFrame = [&](ImVec2 mPos, bool lmbDown, float wheelDelta, bool pressEnter, bool measureTrigger) {
                            io.DeltaTime = 1.0f / 60.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                            io.AddMousePosEvent(mPos.x, mPos.y);
                            if (lmbDown != prevDown) { io.AddMouseButtonEvent(0, lmbDown); prevDown = lmbDown; }
                            if (wheelDelta != 0.0f) { io.AddMouseWheelEvent(0.0f, wheelDelta); }
                            io.AddKeyEvent(ImGuiKey_Enter, pressEnter);
#else
                            io.MousePos = mPos;
                            io.MouseDown[0] = lmbDown;
                            prevDown = lmbDown;
                            io.MouseWheel = wheelDelta;
                            if (io.KeyMap[ImGuiKey_Enter] < 0) io.KeyMap[ImGuiKey_Enter] = 13;
                            const int eIdx = io.KeyMap[ImGuiKey_Enter];
                            if (eIdx >= 0 && eIdx < 512) io.KeysDown[eIdx] = pressEnter;
#endif
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(480.0f, 260.0f), ImGuiCond_Always);
                            ImGui::Begin("V156StripWheelWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            StackSnapshot swSnap = StackSnapshot::Capture();
                            if (ImGui::BeginMenuStrip("##v156_sw_strip", &stripCfg, &stripSt)) {
                                if (ImGui::BeginStripMenu("Actions##v156_sw")) {
                                    const ImVec2 pPos = ImGui::GetWindowPos();
                                    const ImVec2 pSz  = ImGui::GetWindowSize();
                                    popupCenter = ImVec2(pPos.x + pSz.x * 0.5f, pPos.y + pSz.y * 0.5f);
                                    if (ImGui::MenuItemLink("First"))  { firedIdx = 0; totalFires++; }
                                    if (ImGui::MenuItemLink("Second")) { firedIdx = 1; totalFires++; }
                                    if (ImGui::MenuItemLink("Third"))  { firedIdx = 2; totalFires++; }
                                    ImGui::EndStripMenu();
                                }
                                if (measureTrigger && !stripSt._slots_curr.empty()) {
                                    const auto& sl = stripSt._slots_curr[0];
                                    triggerCenter = ImVec2((sl.rect_min.x + sl.rect_max.x) * 0.5f,
                                                           (sl.rect_min.y + sl.rect_max.y) * 0.5f);
                                }
                                ImGui::EndMenuStrip();
                            }
                            swSnap.VerifyBalanced("V156StripWheelWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        // Measure trigger, click to open popup
                        runStripWheelFrame(ImVec2(4.0f, 4.0f), false, 0.0f, false, true);
                        runStripWheelFrame(triggerCenter, false, 0.0f, false, false);
                        runStripWheelFrame(triggerCenter, true,  0.0f, false, false);
                        runStripWheelFrame(triggerCenter, false, 0.0f, false, false);
                        runStripWheelFrame(triggerCenter, false, 0.0f, false, false);
                        IMGEE_TEST_CHECK(stripSt.is_latched);
                        IMGEE_TEST_CHECK(stripSt._wheel_nav_item_count == 3);
                        IMGEE_TEST_CHECK(stripSt._wheel_nav_index == -1);

                        // Move mouse into popup and wheel down twice: -1 -> 0 -> 1 (clamped, zero fires!)
                        runStripWheelFrame(popupCenter, false, 0.0f, false, false);
                        runStripWheelFrame(popupCenter, false, -1.0f, false, false);
                        IMGEE_TEST_CHECK(stripSt._wheel_nav_index == 0);
                        IMGEE_TEST_CHECK(totalFires == 0);
                        runStripWheelFrame(popupCenter, false, -1.0f, false, false);
                        IMGEE_TEST_CHECK(stripSt._wheel_nav_index == 1);
                        IMGEE_TEST_CHECK(totalFires == 0);
                        // Wheel down past end clamps at 2
                        runStripWheelFrame(popupCenter, false, -1.0f, false, false);
                        runStripWheelFrame(popupCenter, false, -1.0f, false, false);
                        IMGEE_TEST_CHECK(stripSt._wheel_nav_index == 2);
                        IMGEE_TEST_CHECK(totalFires == 0);
                        // Wheel up steps back to 1
                        runStripWheelFrame(popupCenter, false, +1.0f, false, false);
                        IMGEE_TEST_CHECK(stripSt._wheel_nav_index == 1);
                        IMGEE_TEST_CHECK(totalFires == 0);

                        // Press Enter -> activates item 1 ("Second") and closes popup cleanly
                        runStripWheelFrame(popupCenter, false, 0.0f, true, false);
                        runStripWheelFrame(popupCenter, false, 0.0f, false, false);
                        IMGEE_TEST_CHECK(totalFires == 1);
                        IMGEE_TEST_CHECK(firedIdx == 1);
                        IMGEE_TEST_CHECK(!stripSt.is_latched);
                        IMGEE_TEST_CHECK(stripSt._wheel_nav_index == -1);
                    }
                }

                // 7za. v1.5.6 Round-2 Polish Regressions (<small>+code wrap, 2-col table cell width,
                //      uniform text/icon keycap height, and Tab 1 non-scrolling fit at 900x660):
                {
                    // 1. <small> with inline code capsules wraps back to paragraph left margin (no narrow vertical sliver):
                    {
                        ImGui::SetFontRole(ImGui::ImFontRole::Regular, atlasFonts.regular16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Small, atlasFonts.compact12);
                        ImGui::SetFontRole(ImGui::ImFontRole::Monospace, atlasFonts.compact12);

                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Always);
                        ImGui::Begin("V156SmallWrapWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot swSnap = StackSnapshot::Capture();

                        ImGui::MarkdownConfig r2MdCfg;
                        r2MdCfg.wrapWidth = 340.0f;
                        const float y0 = ImGui::GetCursorScreenPos().y;
                        const char* reproSmall =
                            "<small>In C++/Lua, passing `< 0` (e.g. `-1`) selects click-only mode; "
                            "`0..5` defensively clamps to `6`.</small>";
                        ImGui::MarkdownExt(reproSmall, std::strlen(reproSmall), &r2MdCfg, true);
                        const float y1 = ImGui::GetCursorScreenPos().y;
                        const float smallH = y1 - y0;
                        // At 340px width and 12px font, this fits in 2-3 lines (~26..58px), NEVER a 100px+ narrow sliver!
                        IMGEE_TEST_CHECK(smallH > 12.0f && smallH < 68.0f);

                        // 2. CalcCellVisualWidth strips multi-tag <key>/<icon> markup accurately:
                        const char* keyComboCell = "<key>Opt</key>+<key>Wheel</key>";
                        ImGui::TableCell tc;
                        tc.start = keyComboCell;
                        tc.end   = keyComboCell + std::strlen(keyComboCell);
                        const float measuredW = ImGui::TableDetail::CalcCellVisualWidth(tc, false, r2MdCfg);
                        const float rawMarkupW = ImGui::CalcTextSize(keyComboCell).x;
                        IMGEE_TEST_CHECK(measuredW > 20.0f && measuredW < rawMarkupW * 0.72f);

                        // 3. Key("Alt") and Key("↑") share identical uniform height & integer-snapped origin:
                        ImGui::Key("Alt");
                        const ImVec2 altMin = ImGui::GetItemRectMin();
                        const ImVec2 altMax = ImGui::GetItemRectMax();
                        ImGui::SameLine();
                        ImGui::Key("\xE2\x86\x91");
                        const ImVec2 arrMin = ImGui::GetItemRectMin();
                        const ImVec2 arrMax = ImGui::GetItemRectMax();
                        const float altH = altMax.y - altMin.y;
                        const float arrH = arrMax.y - arrMin.y;
                        IMGEE_TEST_CHECK(std::fabs(altH - arrH) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(altMin.y - arrMin.y) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(arrMin.x - std::floor(arrMin.x)) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(arrMin.y - std::floor(arrMin.y)) < 0.001f);

                        swSnap.VerifyBalanced("V156SmallWrapWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                        ImGui::ClearFontRoles();
                    }

                    // 4. Tab 1 Overview remains strictly non-scrolling at default 900x660 window size:
                    {
                        bool tab1Scrollable = true;
                        for (int r2Frame = 0; r2Frame < 3; ++r2Frame) {
                            ImGui::SetImGeeDemoTab(0);
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(900.0f, 660.0f), ImGuiCond_Always);
                            ImGui::Begin("V156Tab1FitWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            ImGui::ShowImGeeDemoContent("##v156_tab1_fit");
                            ImGui::End();
                            // Inspect child window scroll max across all windows containing ##imgee_demo_tabs_region
                            ImGuiContext& r2Ctx = *ImGui::GetCurrentContext();
                            for (int wi = 0; wi < r2Ctx.Windows.Size; ++wi) {
                                if (r2Ctx.Windows[wi] && std::strstr(r2Ctx.Windows[wi]->Name, "imgee_demo_tabs_region") &&
                                    std::strstr(r2Ctx.Windows[wi]->Name, "V156Tab1FitWin")) {
                                    tab1Scrollable = (r2Ctx.Windows[wi]->ScrollMax.y > 0.5f);
                                }
                            }
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }
                        IMGEE_TEST_CHECK(!tab1Scrollable);
                    }
                }

                // 7zb. Mixed Text + Inline Vector Icons inside <key>/<kbd> and ImGui::Key/Kbd:
                {
                    // Verify symmetric *-caret aliases alongside *-arrow aliases
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("up-arrow") == "arrow-up");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("down-arrow") == "arrow-down");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("left-arrow") == "arrow-left");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("right-arrow") == "arrow-right");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("up-caret") == "caret-up");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("down-caret") == "caret-down");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("left-caret") == "caret-left");
                    IMGEE_TEST_CHECK(ImGui::NormalizeIconName("right-caret") == "caret-right");

                    // Tokenization ordering & segment preservation
                    std::vector<ImGui::Detail::KbdSegment> kbdSegs;
                    auto tokenizeLabel = [&](const char* lbl) {
                        ImGui::Detail::TokenizeKbdLabel(lbl, ImGui::FindRenderedTextEnd(lbl), kbdSegs);
                    };

                    tokenizeLabel("Hello <icon arrow-up />");
                    IMGEE_TEST_CHECK(kbdSegs.size() == 2);
                    IMGEE_TEST_CHECK(!kbdSegs[0].is_icon && kbdSegs[0].text == "Hello ");
                    IMGEE_TEST_CHECK(kbdSegs[1].is_icon && kbdSegs[1].text == "arrow-up");

                    tokenizeLabel("Shift+:up-arrow:");
                    IMGEE_TEST_CHECK(kbdSegs.size() == 2);
                    IMGEE_TEST_CHECK(!kbdSegs[0].is_icon && kbdSegs[0].text == "Shift+");
                    IMGEE_TEST_CHECK(kbdSegs[1].is_icon && kbdSegs[1].text == "arrow-up");

                    tokenizeLabel(":arrow-up: Up");
                    IMGEE_TEST_CHECK(kbdSegs.size() == 2);
                    IMGEE_TEST_CHECK(kbdSegs[0].is_icon && kbdSegs[0].text == "arrow-up");
                    IMGEE_TEST_CHECK(!kbdSegs[1].is_icon && kbdSegs[1].text == " Up");

                    tokenizeLabel(":left-arrow: / :right-arrow:");
                    IMGEE_TEST_CHECK(kbdSegs.size() == 3);
                    IMGEE_TEST_CHECK(kbdSegs[0].is_icon && kbdSegs[0].text == "arrow-left");
                    IMGEE_TEST_CHECK(!kbdSegs[1].is_icon && kbdSegs[1].text == " / ");
                    IMGEE_TEST_CHECK(kbdSegs[2].is_icon && kbdSegs[2].text == "arrow-right");

                    tokenizeLabel("Shift+\xE2\x86\x91"); // Shift+↑
                    IMGEE_TEST_CHECK(kbdSegs.size() == 2);
                    IMGEE_TEST_CHECK(!kbdSegs[0].is_icon && kbdSegs[0].text == "Shift+");
                    IMGEE_TEST_CHECK(kbdSegs[1].is_icon && kbdSegs[1].text == "arrow-up");

                    tokenizeLabel("up-caret");
                    IMGEE_TEST_CHECK(kbdSegs.size() == 1);
                    IMGEE_TEST_CHECK(kbdSegs[0].is_icon && kbdSegs[0].text == "caret-up");

                    tokenizeLabel("\xE2\x86\x91"); // ↑ icon-only
                    IMGEE_TEST_CHECK(kbdSegs.size() == 1);
                    IMGEE_TEST_CHECK(kbdSegs[0].is_icon && kbdSegs[0].text == "arrow-up");

                    // End-to-end rendering width & stack balance in C++, Markdown, and StyledText
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(520.0f, 400.0f), ImGuiCond_Always);
                    ImGui::Begin("V156MixedKbdWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot kbdSnap = StackSnapshot::Capture();

                    auto measureMdKeyWidth = [&](const char* mdText) -> float {
                        ImGui::MarkdownConfig kbdMdCfg;
                        kbdMdCfg.wrapWidth = 480.0f;
                        ImGui::MarkdownExt(mdText, std::strlen(mdText), &kbdMdCfg, true);
                        return ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
                    };

                    // Markdown mixed text + icons preserve both text and icons (wider than text-only)
                    const float wMdHelloTextOnly = measureMdKeyWidth("<key>Hello </key>");
                    const float wMdHelloArrow    = measureMdKeyWidth("<key>Hello :arrow-up:</key>");
                    IMGEE_TEST_CHECK(wMdHelloArrow > wMdHelloTextOnly + 6.0f);

                    const float wMdShiftTextOnly = measureMdKeyWidth("<key>Shift+</key>");
                    const float wMdShiftUpArrow  = measureMdKeyWidth("<key>Shift+:up-arrow:</key>");
                    IMGEE_TEST_CHECK(wMdShiftUpArrow > wMdShiftTextOnly + 6.0f);

                    const float wMdUpTextOnly    = measureMdKeyWidth("<key> Up</key>");
                    const float wMdArrowUpText   = measureMdKeyWidth("<key>:arrow-up: Up</key>");
                    IMGEE_TEST_CHECK(wMdArrowUpText > wMdUpTextOnly + 6.0f);

                    const float wMdSlashOnly     = measureMdKeyWidth("<key> / </key>");
                    const float wMdLeftRight     = measureMdKeyWidth("<key>:left-arrow: / :right-arrow:</key>");
                    IMGEE_TEST_CHECK(wMdLeftRight > wMdSlashOnly + 12.0f);

                    // Existing icon-only <key>:arrow-up:</key> matches ImGui::Key("↑") identically
                    const float wMdIconOnly = measureMdKeyWidth("<key>:arrow-up:</key>");
                    const float hMdIconOnly = ImGui::GetItemRectMax().y - ImGui::GetItemRectMin().y;

                    ImGui::Key("\xE2\x86\x91");
                    const float wCppIconOnly = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
                    const float hCppIconOnly = ImGui::GetItemRectMax().y - ImGui::GetItemRectMin().y;
                    IMGEE_TEST_CHECK(std::fabs(wMdIconOnly - wCppIconOnly) < 0.001f);
                    IMGEE_TEST_CHECK(std::fabs(hMdIconOnly - hCppIconOnly) < 0.001f);

                    // C++ ImGui::Key mixed UTF-8 glyph and :shortcode: render wider than text-only
                    // and match Detail::CalcKbdWidth 1:1
                    ImGui::Key("Shift+");
                    const float wCppShiftOnly = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;

                    ImGui::Key("Shift+\xE2\x86\x91");
                    const float wCppShiftUtf8 = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
                    IMGEE_TEST_CHECK(wCppShiftUtf8 > wCppShiftOnly + 6.0f);
                    IMGEE_TEST_CHECK(std::fabs(wCppShiftUtf8 - ImGui::Detail::CalcKbdWidth("Shift+\xE2\x86\x91")) < 0.001f);

                    ImGui::Key("Shift+:down-arrow:");
                    const float wCppShiftShort = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
                    IMGEE_TEST_CHECK(wCppShiftShort > wCppShiftOnly + 6.0f);
                    IMGEE_TEST_CHECK(std::fabs(wCppShiftShort - wCppShiftUtf8) < 0.001f);
                    IMGEE_TEST_CHECK(std::fabs(wCppShiftShort - ImGui::Detail::CalcKbdWidth("Shift+:down-arrow:")) < 0.001f);

                    // StyledText mixed text + icon keycaps wrap & render identically
                    const float styledY0 = ImGui::GetCursorScreenPos().y;
                    ImGui::StyledText("<key>Hello :arrow-up:</key> <key>Shift+\xE2\x86\x91</key>");
                    const float styledY1 = ImGui::GetCursorScreenPos().y;
                    IMGEE_TEST_CHECK(styledY1 > styledY0);

                    kbdSnap.VerifyBalanced("V156MixedKbdWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }

                // 7zc. Unified Capsule Parity Matrix (Badge/Tag, Pill, Key/Kbd across C++, Markdown, StyledText):
                {
                    // 1. Markdown ParseMarkdownTagStyle attribute parity across all spellings
                    {
                        auto st1 = ImGui::ParseMarkdownTagStyle("Esc", "text=black bgcol=white", true, true, false);
                        IMGEE_TEST_CHECK(st1.bg_color == "white" && st1.fg_color == "black");

                        auto st2 = ImGui::ParseMarkdownTagStyle("Esc", "fg=black bg=white", true, true, false);
                        IMGEE_TEST_CHECK(st2.bg_color == "white" && st2.fg_color == "black");

                        auto st3 = ImGui::ParseMarkdownTagStyle("Esc", "bg=white fg=black", true, true, false);
                        IMGEE_TEST_CHECK(st3.bg_color == "white" && st3.fg_color == "black");

                        auto st4 = ImGui::ParseMarkdownTagStyle("Esc", "white black", true, true, false);
                        IMGEE_TEST_CHECK(st4.bg_color == "white" && st4.fg_color == "black");

                        auto st5 = ImGui::ParseMarkdownTagStyle("Esc", "=white", true, true, false);
                        IMGEE_TEST_CHECK(st5.bg_color == "white" && st5.fg_color.empty());

                        auto st6 = ImGui::ParseMarkdownTagStyle("Abort", "danger", true, true, false);
                        IMGEE_TEST_CHECK(st6.bg_color == "danger" && st6.fg_color.empty());

                        auto st7 = ImGui::ParseMarkdownTagStyle("Enter", "fg=gold", true, true, false);
                        IMGEE_TEST_CHECK(st7.bg_color.empty() && st7.color_param.empty() && st7.fg_color == "gold");

                        auto st8 = ImGui::ParseMarkdownTagStyle("Fly", "background=#1e3a5f textcolor=gold", true, true, false);
                        IMGEE_TEST_CHECK(st8.bg_color == "#1e3a5f" && st8.fg_color == "gold");

                        // Preserves inline <icon ... /> tokens in-order for capsules
                        auto st9 = ImGui::ParseMarkdownTagStyle("Hello <icon arrow-up />", "success", true, true, false);
                        IMGEE_TEST_CHECK(st9.clean_text == "Hello <icon arrow-up />");
                        IMGEE_TEST_CHECK(ImGui::Detail::StripCapsuleIconTags(st9.clean_text.c_str(), false) == "Hello ");
                    }

                    // 2. StyledText ParseStyledCapsuleTag attribute parity across all spellings
                    {
                        ImGui::Detail::StyledCapsuleSpec sp;
                        ImGui::Detail::ParseStyledCapsuleTag("key text=black bgcol=white", sp);
                        IMGEE_TEST_CHECK(sp.has_bg && !sp.bg_is_default && sp.has_fg);
                        IMGEE_TEST_CHECK(sp.bg_col.x > 0.99f && sp.fg_col.x < 0.01f);

                        ImGui::Detail::ParseStyledCapsuleTag("key fg=black bg=white", sp);
                        IMGEE_TEST_CHECK(sp.has_bg && sp.has_fg && sp.bg_col.x > 0.99f && sp.fg_col.x < 0.01f);

                        ImGui::Detail::ParseStyledCapsuleTag("badge bg=white fg=black", sp);
                        IMGEE_TEST_CHECK(sp.has_bg && sp.has_fg && sp.bg_col.x > 0.99f && sp.fg_col.x < 0.01f);

                        ImGui::Detail::ParseStyledCapsuleTag("pill white black", sp);
                        IMGEE_TEST_CHECK(sp.has_bg && sp.has_fg && sp.bg_col.x > 0.99f && sp.fg_col.x < 0.01f);

                        ImGui::Detail::ParseStyledCapsuleTag("key=white", sp);
                        IMGEE_TEST_CHECK(sp.has_bg && !sp.has_fg && sp.bg_col.x > 0.99f);

                        ImGui::Detail::ParseStyledCapsuleTag("tag=danger", sp);
                        IMGEE_TEST_CHECK(sp.has_bg && !sp.has_fg && sp.bg_col.x > 0.80f && sp.bg_col.y < 0.25f);

                        ImGui::Detail::ParseStyledCapsuleTag("key fg=gold", sp);
                        IMGEE_TEST_CHECK(!sp.has_bg && sp.has_fg && sp.fg_col.x > 0.95f && sp.fg_col.y > 0.75f);

                        ImGui::Detail::ParseStyledCapsuleTag("key icon=arrow-up /", sp);
                        IMGEE_TEST_CHECK(sp.is_self_closing && sp.icon_name == "arrow-up");
                    }

                    // 3. Badge/Pill tokenization keeps bare text like "OK"/"WARNING" as text while rescuing inline icons
                    {
                        std::vector<ImGui::Detail::CapsuleSegment> capSegs;
                        const char* okLbl = "OK";
                        ImGui::Detail::TokenizeCapsuleLabel(okLbl, okLbl + 2, capSegs, false);
                        IMGEE_TEST_CHECK(capSegs.size() == 1 && !capSegs[0].is_icon && capSegs[0].text == "OK");

                        const char* warnLbl = "WARNING";
                        ImGui::Detail::TokenizeCapsuleLabel(warnLbl, warnLbl + 7, capSegs, false);
                        IMGEE_TEST_CHECK(capSegs.size() == 1 && !capSegs[0].is_icon && capSegs[0].text == "WARNING");

                        const char* mixLbl = ":left-arrow: / :right-arrow:";
                        ImGui::Detail::TokenizeCapsuleLabel(mixLbl, mixLbl + std::strlen(mixLbl), capSegs, false);
                        IMGEE_TEST_CHECK(capSegs.size() == 3);
                        IMGEE_TEST_CHECK(capSegs[0].is_icon && capSegs[0].text == "arrow-left");
                        IMGEE_TEST_CHECK(!capSegs[1].is_icon && capSegs[1].text == " / ");
                        IMGEE_TEST_CHECK(capSegs[2].is_icon && capSegs[2].text == "arrow-right");
                    }

                    // 4. Optical advance math & live rendering matrix (C++, Markdown, StyledText)
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(640.0f, 480.0f), ImGuiCond_Always);
                    ImGui::Begin("V156CapsuleParityWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot paritySnap = StackSnapshot::Capture();

                    const float pFontSz = ImGui::GetFontSize();
                    const float pInnerSz = ImMax(8.0f, std::round(pFontSz * 0.84f));
                    const float pIconSz = std::round(pInnerSz * 0.92f);

                    // Tight optical advance for vertical arrows when mixed vs explicit space vs full icon_sz
                    const float wShiftTight  = ImGui::Detail::CalcKbdWidth("Shift+:up-arrow:");
                    const float wShiftSpaced = ImGui::Detail::CalcKbdWidth("Shift+ :up-arrow:");
                    const float wShiftBare   = ImGui::Detail::CalcKbdWidth("Shift+");
                    IMGEE_TEST_CHECK(wShiftTight < wShiftSpaced);
                    IMGEE_TEST_CHECK(wShiftTight > wShiftBare + 2.0f);
                    IMGEE_TEST_CHECK(wShiftTight < wShiftBare + pIconSz);

                    // Standalone icon-only keycaps keep identical uniform widths across all 4 arrows
                    const float wSoloUp    = ImGui::Detail::CalcKbdWidth(":up-arrow:");
                    const float wSoloRight = ImGui::Detail::CalcKbdWidth(":right-arrow:");
                    const float wSoloDown  = ImGui::Detail::CalcKbdWidth(":down-arrow:");
                    const float wSoloLeft  = ImGui::Detail::CalcKbdWidth(":left-arrow:");
                    IMGEE_TEST_CHECK(std::fabs(wSoloUp - wSoloRight) < 0.001f);
                    IMGEE_TEST_CHECK(std::fabs(wSoloUp - wSoloDown) < 0.001f);
                    IMGEE_TEST_CHECK(std::fabs(wSoloUp - wSoloLeft) < 0.001f);

                    // New C++ ImGui::Key / ImGui::Kbd color & variant overloads compile & match 1-arg width
                    const ImVec4 pWhite(1.0f, 1.0f, 1.0f, 1.0f);
                    const ImVec4 pBlack(0.0f, 0.0f, 0.0f, 1.0f);
                    const ImVec4 pGold(1.0f, 0.84f, 0.0f, 1.0f);
                    ImGui::Key("Space");
                    const float wKeyDef = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
                    ImGui::Key("Space", pWhite, &pBlack);
                    IMGEE_TEST_CHECK(std::fabs((ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x) - wKeyDef) < 0.001f);
                    ImGui::Key("Space", static_cast<const ImVec4*>(nullptr), &pGold);
                    IMGEE_TEST_CHECK(std::fabs((ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x) - wKeyDef) < 0.001f);
                    ImGui::Key("Space", IM_COL32(255, 255, 255, 255), IM_COL32(0, 0, 0, 255));
                    IMGEE_TEST_CHECK(std::fabs((ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x) - wKeyDef) < 0.001f);
                    ImGui::Kbd("Space", ImGui::ImGuiBadgeVariant_Danger);
                    IMGEE_TEST_CHECK(std::fabs((ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x) - wKeyDef) < 0.001f);

                    // C++ Badge and Pill mixed text + inline icons match CalcCapsuleWidth 1:1
                    ImGui::Badge("Hello ", ImGui::ImGuiBadgeVariant_Primary);
                    const float wBadgePlain = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
                    ImGui::Badge("Hello :arrow-up:", ImGui::ImGuiBadgeVariant_Primary);
                    const float wBadgeMix = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
                    IMGEE_TEST_CHECK(wBadgeMix > wBadgePlain + 4.0f);
                    IMGEE_TEST_CHECK(std::fabs(wBadgeMix - ImGui::Detail::CalcCapsuleWidth("Hello :arrow-up:", false)) < 0.001f);

                    ImGui::Pill(" / ", ImGui::ImGuiBadgeVariant_Info);
                    const float wPillPlain = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
                    ImGui::Pill(":left-arrow: / :right-arrow:", ImGui::ImGuiBadgeVariant_Info);
                    const float wPillMix = ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
                    IMGEE_TEST_CHECK(wPillMix > wPillPlain + 8.0f);
                    IMGEE_TEST_CHECK(std::fabs(wPillMix - ImGui::Detail::CalcCapsuleWidth(":left-arrow: / :right-arrow:", true)) < 0.001f);

                    // Markdown end-to-end attribute & mixed-run matrix across all 3 capsule families
                    ImGui::MarkdownConfig parityMdCfg;
                    parityMdCfg.wrapWidth = 580.0f;
                    const char* parityMdDoc =
                        "<badge text=black bgcol=white>Hello :arrow-up:</badge> "
                        "<tag fg=black bg=white>Shift+:up-arrow:</tag> "
                        "<pill bg=white fg=black>:left-arrow: / :right-arrow:</pill> "
                        "<pill=info>:plane: AIRBORNE</pill> "
                        "<key text=black bgcol=white>Shift+:up-arrow:</key> "
                        "<key fg=black bg=white>Shift+\xE2\x86\x91</key> "
                        "<key white black>Esc</key> "
                        "<key=white>Space</key> "
                        "<key=danger>Abort</key> "
                        "<key fg=gold>Enter</key>";
                    const float mdY0 = ImGui::GetCursorScreenPos().y;
                    ImGui::MarkdownExt(parityMdDoc, std::strlen(parityMdDoc), &parityMdCfg, true);
                    IMGEE_TEST_CHECK(ImGui::GetCursorScreenPos().y > mdY0);

                    // StyledText end-to-end attribute & mixed-run matrix across all 3 capsule families
                    const char* parityStyledDoc =
                        "<badge text=black bgcol=white>Hello :arrow-up:</badge> "
                        "<tag fg=black bg=white>Shift+:up-arrow:</tag> "
                        "<pill bg=white fg=black>:left-arrow: / :right-arrow:</pill> "
                        "<pill=info>:plane: AIRBORNE</pill> "
                        "<key text=black bgcol=white>Shift+:up-arrow:</key> "
                        "<key fg=black bg=white>Shift+\xE2\x86\x91</key> "
                        "<key white black>Esc</key> "
                        "<key=white>Space</key> "
                        "<key=danger>Abort</key> "
                        "<key fg=gold>Enter</key> "
                        "<key icon=arrow-up />";
                    const float stY0 = ImGui::GetCursorScreenPos().y;
                    ImGui::StyledTextWrapped("%s", parityStyledDoc);
                    IMGEE_TEST_CHECK(ImGui::GetCursorScreenPos().y > stY0);

                    paritySnap.VerifyBalanced("V156CapsuleParityWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }

                // 7zd. Geometry-Driven Vector Icon Bounds Self-Verification (All 28 Canonical Icons):
                {
                    static const char* const kAll28Icons[28] = {
                        "undo", "redo", "external-link",
                        "caret-up", "caret-down", "caret-left", "caret-right",
                        "arrow-up", "arrow-down", "arrow-left", "arrow-right",
                        "check", "cross", "plus", "minus",
                        "gear", "info", "lightbulb", "important",
                        "warning", "caution", "star",
                        "search", "plane", "circle", "square",
                        "ouroboros", "ouroboros-alt"
                    };

                    // Alias normalization & default fallback check
                    float aliasMin = 0.0f, aliasMax = 0.0f, canonMin = 0.0f, canonMax = 0.0f;
                    ImGui::GetVectorIconHorizontalBounds("up-arrow", aliasMin, aliasMax);
                    ImGui::GetVectorIconHorizontalBounds("arrow-up", canonMin, canonMax);
                    IMGEE_TEST_CHECK(std::fabs(aliasMin - canonMin) < 0.0001f);
                    IMGEE_TEST_CHECK(std::fabs(aliasMax - canonMax) < 0.0001f);

                    float unkMin = 0.0f, unkMax = 0.0f;
                    ImGui::GetVectorIconHorizontalBounds("nonexistent-icon", unkMin, unkMax);
                    IMGEE_TEST_CHECK(std::fabs(unkMin - 0.10f) < 0.0001f);
                    IMGEE_TEST_CHECK(std::fabs(unkMax - 0.90f) < 0.0001f);

                    // Draw every canonical icon at 24px into a real window draw list with AA flags
                    // cleared and assert GetVectorIconHorizontalBounds + CalcInlineIconAdvance match
                    // the real rendered VtxBuffer inked [min_x, max_x] for all 28 icons.
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(320.0f, 200.0f), ImGuiCond_Always);
                    ImGui::Begin("V156IconBoundsWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot ibSnap = StackSnapshot::Capture();

                    ImDrawList* ibDl = ImGui::GetWindowDrawList();
                    const ImDrawListFlags savedIbFlags = ibDl->Flags;
                    ibDl->Flags &= ~(ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedFill);

                    const float probeSize = 24.0f;
                    const ImVec2 probeOrigin(64.0f, 64.0f);
                    for (int iconIdx = 0; iconIdx < 28; ++iconIdx) {
                        const char* iconName = kAll28Icons[iconIdx];
                        const int vtxStart = ibDl->VtxBuffer.Size;
                        const bool drawn = ImGui::DrawVectorIcon(ibDl, probeOrigin, probeSize, IM_COL32(255, 255, 255, 255), iconName);
                        IMGEE_TEST_CHECK(drawn);
                        IMGEE_TEST_CHECK(ibDl->VtxBuffer.Size > vtxStart);

                        float realMinX = FLT_MAX;
                        float realMaxX = -FLT_MAX;
                        for (int vi = vtxStart; vi < ibDl->VtxBuffer.Size; ++vi) {
                            const ImDrawVert& vtx = ibDl->VtxBuffer[vi];
                            if ((vtx.col >> 24) == 0) continue;
                            if (vtx.pos.x < realMinX) realMinX = vtx.pos.x;
                            if (vtx.pos.x > realMaxX) realMaxX = vtx.pos.x;
                        }
                        const float realMinF = (realMinX - probeOrigin.x) / probeSize;
                        const float realMaxF = (realMaxX - probeOrigin.x) / probeSize;
                        const float realW    = realMaxF - realMinF;
                        IMGEE_TEST_CHECK(realW > 0.30f && realW < 1.05f);

                        float declMinF = 0.0f, declMaxF = 0.0f;
                        ImGui::GetVectorIconHorizontalBounds(iconName, declMinF, declMaxF);
                        IMGEE_TEST_CHECK(std::fabs(declMinF - realMinF) <= 0.025f);
                        IMGEE_TEST_CHECK(std::fabs(declMaxF - realMaxF) <= 0.025f);

                        const float adv = ImGui::Detail::CalcInlineIconAdvance(iconName, probeSize, true);
                        const float realInkPx = realW * probeSize;
                        // Strictly wider than inked pixels (zero overflow into adjacent text)
                        // and tightly bounded (no bloated phantom gap)
                        IMGEE_TEST_CHECK(adv >= realInkPx + probeSize * 0.10f);
                        IMGEE_TEST_CHECK(adv <= realInkPx + probeSize * 0.18f);

                        // Inked midpoint alignment produces balanced left/right gaps inside [0..adv]
                        const float inkMidPx = (declMinF + declMaxF) * 0.5f * probeSize;
                        const float placedOriginX = adv * 0.5f - inkMidPx;
                        const float leftGap  = placedOriginX + realMinF * probeSize;
                        const float rightGap = adv - (placedOriginX + realMaxF * probeSize);
                        IMGEE_TEST_CHECK(leftGap > 0.5f && rightGap > 0.5f);
                        IMGEE_TEST_CHECK(std::fabs(leftGap - rightGap) <= probeSize * 0.03f);
                    }

                    ibDl->Flags = savedIbFlags;
                    ibSnap.VerifyBalanced("V156IconBoundsWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }

                // 7ze. Recursive Multi-Line Block Scoping & Backdrop Context Inheritance:
                {
                    ImGui::StyleColorsCharcoal();
                    ImGui::SetFontRole(ImGui::ImFontRole::Regular,   atlasFonts.regular16);
                    ImGui::SetFontRole(ImGui::ImFontRole::Bold,      atlasFonts.bold16);
                    ImGui::SetFontRole(ImGui::ImFontRole::Small,     atlasFonts.compact12);
                    ImGui::SetFontRole(ImGui::ImFontRole::BoldLarge, atlasFonts.wideBold24);

                    // Temporary probe tag to observe live ImGui font size, WindowBg, and Text color inside wrappers
                    struct WrapperProbeState {
                        int    hits       = 0;
                        float  fontSz     = 0.0f;
                        ImVec4 winBg      = ImVec4(0, 0, 0, 0);
                        ImVec4 textCol    = ImVec4(0, 0, 0, 0);
                    };
                    static WrapperProbeState s_WrapProbe;
                    ImGui::RegisterMarkdownTag("wrap_probe", [](const std::string&, const std::string&) {
                        ++s_WrapProbe.hits;
                        s_WrapProbe.fontSz  = ImGui::GetFontSize();
                        s_WrapProbe.winBg   = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
                        s_WrapProbe.textCol = ImGui::GetStyle().Colors[ImGuiCol_Text];
                        ImGui::Dummy(ImVec2(0.0f, 0.0f));
                    });

                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(640.0f, 700.0f), ImGuiCond_Always);
                    ImGui::Begin("V156BlockScopeWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot bsSnap = StackSnapshot::Capture();

                    ImGui::MarkdownConfig bsMdCfg;
                    bsMdCfg.wrapWidth = 580.0f;

                    // 1. Multi-line <huge> wrapping a GFM table parses as a real ImGui table
                    //    and preserves BoldLarge (24px) inside cells without clobbering back to Regular (16px).
                    {
                        const char* regTableMd =
                            "| Col 1 | Col 2 |\n"
                            "| --- | --- |\n"
                            "| <key>Shift+:up-arrow:</key> | OK |\n";
                        ImGui::PushID("bs_reg_tbl");
                        const float regY0 = ImGui::GetCursorScreenPos().y;
                        ImGui::MarkdownExt(regTableMd, std::strlen(regTableMd), &bsMdCfg, true);
                        const float regTableH = ImGui::GetCursorScreenPos().y - regY0;
                        ImGui::PopID();

                        const int tablesBeforeHuge = ImGui::GetCurrentContext()->Tables.GetBufSize();
                        s_WrapProbe = WrapperProbeState();
                        const char* hugeTableMd =
                            "<huge>\n"
                            "| Col 1 | Col 2 |\n"
                            "| --- | --- |\n"
                            "| <key>Shift+:up-arrow:</key> | OK <wrap_probe>x</wrap_probe> |\n"
                            "</huge>";
                        ImGui::PushID("bs_huge_tbl");
                        const float hugeY0 = ImGui::GetCursorScreenPos().y;
                        ImGui::MarkdownExt(hugeTableMd, std::strlen(hugeTableMd), &bsMdCfg, true);
                        const float hugeTableH = ImGui::GetCursorScreenPos().y - hugeY0;
                        ImGui::PopID();
                        const int tablesAfterHuge = ImGui::GetCurrentContext()->Tables.GetBufSize();

                        IMGEE_TEST_CHECK(tablesAfterHuge > tablesBeforeHuge);
                        IMGEE_TEST_CHECK(s_WrapProbe.hits == 1);
                        IMGEE_TEST_CHECK(s_WrapProbe.fontSz >= 22.0f);
                        IMGEE_TEST_CHECK(hugeTableH > regTableH + 6.0f);
                    }

                    // 2. Multi-line <small>Line 1\nLine 2</small> renders as 2 lines while
                    //    single-line <small> + inline code stays compact.
                    {
                        const char* small1Line = "<small>Line 1</small>";
                        const float s1Y0 = ImGui::GetCursorScreenPos().y;
                        ImGui::MarkdownExt(small1Line, std::strlen(small1Line), &bsMdCfg, true);
                        const float small1H = ImGui::GetCursorScreenPos().y - s1Y0;

                        const char* small2Line = "<small>Line 1\nLine 2</small>";
                        const float s2Y0 = ImGui::GetCursorScreenPos().y;
                        ImGui::MarkdownExt(small2Line, std::strlen(small2Line), &bsMdCfg, true);
                        const float small2H = ImGui::GetCursorScreenPos().y - s2Y0;
                        IMGEE_TEST_CHECK(small2H > small1H + 8.0f);

                        ImGui::MarkdownConfig smallInlineCfg = bsMdCfg;
                        smallInlineCfg.wrapWidth = 340.0f;
                        const char* smallCode =
                            "<small>In C++/Lua, passing `< 0` (e.g. `-1`) selects click-only mode; "
                            "`0..5` clamps to `6`.</small>";
                        const float scY0 = ImGui::GetCursorScreenPos().y;
                        ImGui::MarkdownExt(smallCode, std::strlen(smallCode), &smallInlineCfg, true);
                        const float scH = ImGui::GetCursorScreenPos().y - scY0;
                        IMGEE_TEST_CHECK(scH > 10.0f && scH < 68.0f);
                    }

                    // 3. Single-line AND multi-line <bg #FFF199> push composited light WindowBg,
                    //    auto-contrast dark ink when fg is omitted, render nested <key> with light-mode
                    //    matte face color, and render nested GFM tables with zero splitter assertions.
                    {
                        ImDrawList* bsDl = ImGui::GetWindowDrawList();
                        const int vtxBeforeBg1 = bsDl->VtxBuffer.Size;
                        s_WrapProbe = WrapperProbeState();
                        const char* singleBgMd = "<bg #FFF199>Press <key>Shift+A</key> <wrap_probe>p</wrap_probe></bg>";
                        ImGui::MarkdownExt(singleBgMd, std::strlen(singleBgMd), &bsMdCfg, true);

                        IMGEE_TEST_CHECK(s_WrapProbe.hits == 1);
                        const float probeBgLum = s_WrapProbe.winBg.x * 0.299f + s_WrapProbe.winBg.y * 0.587f + s_WrapProbe.winBg.z * 0.114f;
                        const float probeFgLum = s_WrapProbe.textCol.x * 0.299f + s_WrapProbe.textCol.y * 0.587f + s_WrapProbe.textCol.z * 0.114f;
                        IMGEE_TEST_CHECK(probeBgLum > 0.80f);
                        IMGEE_TEST_CHECK(probeFgLum < 0.25f);

                        // Verify light-mode keycap face color (~0.92, 0.93, 0.95) was emitted for <key>Shift+A</key>
                        const ImU32 expectedLightFace = ImGui::GetColorU32(ImVec4(0.92f, 0.93f, 0.95f, 1.0f));
                        bool sawLightKeycapFace = false;
                        for (int vi = vtxBeforeBg1; vi < bsDl->VtxBuffer.Size; ++vi) {
                            if (bsDl->VtxBuffer[vi].col == expectedLightFace) {
                                sawLightKeycapFace = true;
                                break;
                            }
                        }
                        IMGEE_TEST_CHECK(sawLightKeycapFace);

                        // Multi-line <bg #FFF199 black> with nested heading & GFM table + light keycap
                        const int tablesBeforeBgBlock = ImGui::GetCurrentContext()->Tables.GetBufSize();
                        const int vtxBeforeBgBlock = bsDl->VtxBuffer.Size;
                        s_WrapProbe = WrapperProbeState();
                        const char* multiBgMd =
                            "<bg #FFF199 black>\n"
                            "**Quick Reference** <wrap_probe>b</wrap_probe>\n\n"
                            "| Gesture | Action |\n"
                            "| :--- | :--- |\n"
                            "| <key>Shift+:up-arrow:</key> | Step up |\n"
                            "</bg>";
                        ImGui::PushID("bs_bg_tbl");
                        const float bgBlkY0 = ImGui::GetCursorScreenPos().y;
                        ImGui::MarkdownExt(multiBgMd, std::strlen(multiBgMd), &bsMdCfg, true);
                        const float bgBlkH = ImGui::GetCursorScreenPos().y - bgBlkY0;
                        ImGui::PopID();
                        const int tablesAfterBgBlock = ImGui::GetCurrentContext()->Tables.GetBufSize();

                        IMGEE_TEST_CHECK(tablesAfterBgBlock > tablesBeforeBgBlock);
                        IMGEE_TEST_CHECK(bgBlkH > 50.0f);
                        IMGEE_TEST_CHECK(s_WrapProbe.hits == 1);
                        const float blkBgLum = s_WrapProbe.winBg.x * 0.299f + s_WrapProbe.winBg.y * 0.587f + s_WrapProbe.winBg.z * 0.114f;
                        IMGEE_TEST_CHECK(blkBgLum > 0.80f);
                        bool sawLightKeycapInBlock = false;
                        for (int vi = vtxBeforeBgBlock; vi < bsDl->VtxBuffer.Size; ++vi) {
                            if (bsDl->VtxBuffer[vi].col == expectedLightFace) {
                                sawLightKeycapInBlock = true;
                                break;
                            }
                        }
                        IMGEE_TEST_CHECK(sawLightKeycapInBlock);
                    }

                    // 4. Multi-line <color=cyan> wrapping a bullet list renders as a real multi-line list in cyan
                    {
                        s_WrapProbe = WrapperProbeState();
                        const char* cyanListMd =
                            "<color=cyan>\n"
                            "- Item 1 <wrap_probe>c</wrap_probe>\n"
                            "- Item 2\n"
                            "</color>";
                        const float clY0 = ImGui::GetCursorScreenPos().y;
                        ImGui::MarkdownExt(cyanListMd, std::strlen(cyanListMd), &bsMdCfg, true);
                        const float clH = ImGui::GetCursorScreenPos().y - clY0;

                        IMGEE_TEST_CHECK(s_WrapProbe.hits == 1);
                        IMGEE_TEST_CHECK(s_WrapProbe.textCol.x < 0.25f && s_WrapProbe.textCol.y > 0.65f && s_WrapProbe.textCol.z > 0.65f);
                        IMGEE_TEST_CHECK(clH >= ImGui::GetTextLineHeight() * 1.8f);
                    }

                    bsSnap.VerifyBalanced("V156BlockScopeWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                    ImGui::GetCustomMarkdownTags().erase("wrap_probe");
                    ImGui::ClearFontRoles();
                }

                // 7zf. Fenced ```markdown / ```md Default Live Preview, Tri-State Storage & Nesting Safety:
                {
                    struct MdPreviewProbeState {
                        int outerHits  = 0;
                        int nestedHits = 0;
                    };
                    static MdPreviewProbeState s_MdPrevProbe;
                    ImGui::RegisterMarkdownTag("md_prev_probe", [](const std::string& inner, const std::string&) {
                        if (inner == "nested") ++s_MdPrevProbe.nestedHits;
                        else                   ++s_MdPrevProbe.outerHits;
                        ImGui::Dummy(ImVec2(0.0f, 0.0f));
                    });

                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(640.0f, 640.0f), ImGuiCond_Always);
                    ImGui::Begin("V156CodePreviewWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot cpSnap = StackSnapshot::Capture();

                    // 1. Default MarkdownConfig renders ```markdown in live Preview mode
                    ImGui::MarkdownConfig defPrevCfg;
                    IMGEE_TEST_CHECK(defPrevCfg.defaultMarkdownCodeBlockPreview == true);
                    defPrevCfg.wrapWidth = 580.0f;

                    const char* simpleMdFence =
                        "```markdown\n"
                        "**Preview Live** <md_prev_probe>outer</md_prev_probe>\n"
                        "```\n";
                    s_MdPrevProbe = MdPreviewProbeState();
                    ImGui::PushID("prev_default_on");
                    ImGui::MarkdownExt(simpleMdFence, std::strlen(simpleMdFence), &defPrevCfg, true);
                    ImGui::PopID();
                    IMGEE_TEST_CHECK(s_MdPrevProbe.outerHits == 1);

                    // 2. Setting defaultMarkdownCodeBlockPreview = false defaults to Raw mode
                    ImGui::MarkdownConfig rawDefaultCfg = defPrevCfg;
                    rawDefaultCfg.defaultMarkdownCodeBlockPreview = false;
                    s_MdPrevProbe = MdPreviewProbeState();
                    ImGui::PushID("prev_default_off");
                    ImGui::MarkdownExt(simpleMdFence, std::strlen(simpleMdFence), &rawDefaultCfg, true);
                    ImGui::PopID();
                    IMGEE_TEST_CHECK(s_MdPrevProbe.outerHits == 0);

                    // 3. Explicit Raw (0) stored in ImGuiStorage sticks reliably even when default is true
                    const char* rawStickBody = "**Stick Raw** <md_prev_probe>outer</md_prev_probe>";
                    const std::string rawStickFence = std::string("```md\n") + rawStickBody + "\n```\n";
                    ImGui::PushID("prev_stick_raw");
                    {
                        ImGuiStorage* cbStorage = ImGui::GetStateStorage();
                        const ImU32 contentHash = ImHashData(rawStickBody, std::strlen(rawStickBody));
                        char stickIdBuf[48];
                        std::snprintf(stickIdBuf, sizeof(stickIdBuf), "##cb_%08X_%zu", contentHash, static_cast<size_t>(0));
                        const ImGuiID stickCodeId = ImGui::GetID(stickIdBuf);
                        ImGui::PushID(static_cast<int>(stickCodeId));
                        const ImGuiID stickPrevId = ImGui::GetID("##cb_prev_0");
                        ImGui::PopID();
                        cbStorage->SetInt(stickCodeId, 0);
                        cbStorage->SetInt(stickPrevId, 0);
                    }
                    s_MdPrevProbe = MdPreviewProbeState();
                    ImGui::MarkdownExt(rawStickFence.c_str(), rawStickFence.size(), &defPrevCfg, true);
                    ImGui::PopID();
                    IMGEE_TEST_CHECK(s_MdPrevProbe.outerHits == 0);

                    // 4. Quad-backtick ````markdown containing nested ```cpp, nested ```markdown,
                    //    and a GFM table renders in Preview mode with zero ImDrawListSplitter crash,
                    //    and nested ```markdown defaults to Raw (preview_depth > 0)!
                    const char* nestedFenceDoc =
                        "````markdown\n"
                        "**Outer Preview** <md_prev_probe>outer</md_prev_probe>\n\n"
                        "```cpp\n"
                        "int x = 42;\n"
                        "```\n\n"
                        "```markdown\n"
                        "Inner Raw <md_prev_probe>nested</md_prev_probe>\n"
                        "```\n\n"
                        "| Key | Action |\n"
                        "| :--- | :--- |\n"
                        "| <key>Esc</key> | Close |\n"
                        "````\n";
                    s_MdPrevProbe = MdPreviewProbeState();
                    ImGui::PushID("prev_nested_safe");
                    ImGui::MarkdownExt(nestedFenceDoc, std::strlen(nestedFenceDoc), &defPrevCfg, true);
                    ImGui::PopID();
                    IMGEE_TEST_CHECK(s_MdPrevProbe.outerHits == 1);
                    IMGEE_TEST_CHECK(s_MdPrevProbe.nestedHits == 0);
                    IMGEE_TEST_CHECK(ImGui::MarkdownDetail::GetCodeBlockPreviewDepth() == 0);

                    cpSnap.VerifyBalanced("V156CodePreviewWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                    ImGui::GetCustomMarkdownTags().erase("md_prev_probe");
                }

                // 7zg. Tab 8 Split-Pane Markdown Editor (Splitter, Word Wrap, Sync Scroll) & Tab 7 Cleanup:
                {
                    auto runTab8Frame = [&](int tabIdx, auto&& preHook, auto&& postHook) {
                        ImGui::SetImGeeDemoTab(tabIdx);
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(920.0f, 660.0f), ImGuiCond_Always);
                        ImGui::Begin("V156Tab8SplitWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot t8Snap = StackSnapshot::Capture();
                        ImGeeDemoDetail::ImGeeDemoState& t8St =
                            ImGeeDemoDetail::GetOrCreateDemoState(ImGui::GetID("##v156_tab8_split"));
                        preHook(t8St);
                        ImGui::ShowImGeeDemoContent("##v156_tab8_split");
                        postHook(t8St);
                        t8Snap.VerifyBalanced("V156Tab8SplitWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    };

                    // 1. Default split-pane state renders both panes, splitter, Sync Scroll, and (on 1.92.5+) Word Wrap:
                    //    (Frame 0 initializes BeginTabBar and queues Tab 8 selection; Frame 1 renders Tab 8.)
                    runTab8Frame(7,
                        [](ImGeeDemoDetail::ImGeeDemoState&) {},
                        [](ImGeeDemoDetail::ImGeeDemoState&) {});
                    runTab8Frame(7,
                        [](ImGeeDemoDetail::ImGeeDemoState&) {},
                        [](ImGeeDemoDetail::ImGeeDemoState& st) {
                            IMGEE_TEST_CHECK(st.md_show_source == true);
                            IMGEE_TEST_CHECK(st.md_word_wrap == true);
                            IMGEE_TEST_CHECK(st.md_sync_scroll == true);
                            IMGEE_TEST_CHECK(std::fabs(st.md_split_ratio - 0.45f) < 0.001f);
                            IMGEE_TEST_CHECK(st.md_editor_id != 0);
                            IMGEE_TEST_CHECK(st.md_sync_rect_max.x > st.md_sync_rect_min.x);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19250)
                            IMGEE_TEST_CHECK(st.md_wrap_rect_max.x > st.md_wrap_rect_min.x);
                            IMGEE_TEST_CHECK(st.md_wrap_rect_max.x < st.md_sync_rect_min.x);
#endif
                        });

                    // 2. Toggle Word Wrap OFF + Sync Scroll OFF + test splitter clamping at lower bound:
                    runTab8Frame(7,
                        [](ImGeeDemoDetail::ImGeeDemoState& st) {
                            st.md_word_wrap   = false;
                            st.md_sync_scroll = false;
                            st.md_split_ratio = 0.05f;
                        },
                        [](ImGeeDemoDetail::ImGeeDemoState& st) {
                            IMGEE_TEST_CHECK(std::fabs(st.md_split_ratio - 0.15f) < 0.001f);
                            IMGEE_TEST_CHECK(st.md_last_both_scrollable == false);
                        });

                    // 3. Toggle Word Wrap ON + Sync Scroll ON + test splitter clamping at upper bound:
                    runTab8Frame(7,
                        [](ImGeeDemoDetail::ImGeeDemoState& st) {
                            st.md_word_wrap   = true;
                            st.md_sync_scroll = true;
                            st.md_split_ratio = 0.95f;
                        },
                        [](ImGeeDemoDetail::ImGeeDemoState& st) {
                            IMGEE_TEST_CHECK(std::fabs(st.md_split_ratio - 0.85f) < 0.001f);
                        });

                    // 4. Full-width preview mode (Show Editable Source OFF) hides both pane header toggles cleanly:
                    runTab8Frame(7,
                        [](ImGeeDemoDetail::ImGeeDemoState& st) {
                            st.md_show_source = false;
                        },
                        [](ImGeeDemoDetail::ImGeeDemoState& st) {
                            IMGEE_TEST_CHECK(st.md_wrap_rect_max.x == 0.0f);
                            IMGEE_TEST_CHECK(st.md_sync_rect_max.x == 0.0f);
                            st.ResetDemoValues(true);
                            IMGEE_TEST_CHECK(st.md_show_source == true);
                            IMGEE_TEST_CHECK(st.md_word_wrap == true);
                            IMGEE_TEST_CHECK(st.md_sync_scroll == true);
                            IMGEE_TEST_CHECK(std::fabs(st.md_split_ratio - 0.45f) < 0.001f);
                            IMGEE_TEST_CHECK(st.md_cached_cursor_pos == -1);
                        });

                    // 5. Behavioral Two-Way Sync Scroll Verification (guarantees imgui_internal.h sync engine is active,
                    //    handles 16 KB buffer + paste-at-bottom growth, and NEVER snaps back while focused!):
                    {
#if !defined(IMGEE_DEMO_HAS_IMGUI_INTERNAL)
#error "IMGEE_DEMO_HAS_IMGUI_INTERNAL must be defined in smoke suite when imgui_internal.h is present!"
#endif
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        auto setT8Mouse = [&](float mx, float my, bool down, float wheelY = 0.0f) {
                            io.AddMousePosEvent(mx, my);
                            io.AddMouseButtonEvent(0, down);
                            if (wheelY != 0.0f) {
                                io.AddMouseWheelEvent(0.0f, wheelY);
                            }
                        };
#else
                        auto setT8Mouse = [&](float mx, float my, bool down, float wheelY = 0.0f) {
                            io.MousePos     = ImVec2(mx, my);
                            io.MouseDown[0] = down;
                            io.MouseWheel   = wheelY;
                        };
#endif
                        std::string tallMd = "# Sync Scroll Behavioral Test\n\n";
                        for (int ln = 1; ln <= 45; ++ln) {
                            char lineBuf[96];
                            std::snprintf(lineBuf, sizeof(lineBuf), "## Section %02d\n\nParagraph content line %02d for vertical scrolling.\n\n", ln, ln);
                            tallMd += lineBuf;
                        }
                        ImGuiID edWinId = 0;
                        ImGuiID prWinId = 0;
                        setT8Mouse(4.0f, 4.0f, false, 0.0f);
                        runTab8Frame(7,
                            [&](ImGeeDemoDetail::ImGeeDemoState& st) {
                                IMGEE_TEST_CHECK(sizeof(st.md_editor_buf) >= 16384u);
                                std::snprintf(st.md_editor_buf, sizeof(st.md_editor_buf), "%s", tallMd.c_str());
                                st.md_show_source = true;
                                st.md_word_wrap   = true;
                                st.md_sync_scroll = true;
                                st.md_split_ratio = 0.45f;
                                st.md_cached_cursor_pos = -1;
                            },
                            [&](ImGeeDemoDetail::ImGeeDemoState& st) {
                                edWinId = st.md_editor_child_win_id;
                                prWinId = st.md_preview_scroll_win_id;
                            });
                        // Settle layout so both panes report real ScrollMax.y > 0 and sync activates:
                        for (int settle = 0; settle < 2; ++settle) {
                            setT8Mouse(4.0f, 4.0f, false, 0.0f);
                            runTab8Frame(7,
                                [](ImGeeDemoDetail::ImGeeDemoState&) {},
                                [&](ImGeeDemoDetail::ImGeeDemoState& st) {
                                    edWinId = st.md_editor_child_win_id;
                                    prWinId = st.md_preview_scroll_win_id;
                                });
                        }

                        ImGuiWindow* edWin = ImGui::FindWindowByID(edWinId);
                        ImGuiWindow* prWin = ImGui::FindWindowByID(prWinId);
                        IMGEE_TEST_CHECK(edWin != nullptr && prWin != nullptr);
                        IMGEE_TEST_CHECK(edWin->ScrollMax.y > 80.0f);
                        IMGEE_TEST_CHECK(prWin->ScrollMax.y > 80.0f);

                        const ImVec2 edCenter((edWin->Rect().Min.x + edWin->Rect().Max.x) * 0.5f,
                                              (edWin->Rect().Min.y + edWin->Rect().Max.y) * 0.5f);
                        const ImVec2 prCenter((prWin->Rect().Min.x + prWin->Rect().Max.x) * 0.5f,
                                              (prWin->Rect().Min.y + prWin->Rect().Max.y) * 0.5f);

                        // 5a. Forward wheel sync (Editor -> Preview): wheel down over editor, preview MUST follow:
                        setT8Mouse(edCenter.x, edCenter.y, false, 0.0f);
                        runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        for (int w = 0; w < 4; ++w) {
                            setT8Mouse(edCenter.x, edCenter.y, false, -3.0f);
                            runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        }
                        IMGEE_TEST_CHECK(edWin->Scroll.y > 80.0f);
                        IMGEE_TEST_CHECK(prWin->Scroll.y > 80.0f);

                        // 5b. Stability check (zero oscillation on idle frames):
                        const float settledEdY = edWin->Scroll.y;
                        const float settledPrY = prWin->Scroll.y;
                        for (int idle = 0; idle < 2; ++idle) {
                            setT8Mouse(4.0f, 4.0f, false, 0.0f);
                            runTab8Frame(7,
                                [](ImGeeDemoDetail::ImGeeDemoState&) {},
                                [&](ImGeeDemoDetail::ImGeeDemoState&) {
                                    IMGEE_TEST_CHECK(std::fabs(edWin->Scroll.y - settledEdY) <= 1.5f);
                                    IMGEE_TEST_CHECK(std::fabs(prWin->Scroll.y - settledPrY) <= 1.5f);
                                });
                        }

                        // 5c. Reverse wheel sync (Preview -> Editor): wheel preview back to top, editor MUST follow:
                        setT8Mouse(prCenter.x, prCenter.y, false, 0.0f);
                        runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        for (int w = 0; w < 8; ++w) {
                            setT8Mouse(prCenter.x, prCenter.y, false, +8.0f);
                            runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        }
                        IMGEE_TEST_CHECK(prWin->Scroll.y <= 1.0f);
                        IMGEE_TEST_CHECK(edWin->Scroll.y <= 4.0f);

                        // 5d. Sync OFF isolation + Sync Resume alignment:
                        setT8Mouse(edCenter.x, edCenter.y, false, 0.0f);
                        runTab8Frame(7,
                            [](ImGeeDemoDetail::ImGeeDemoState& st) { st.md_sync_scroll = false; },
                            [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        for (int w = 0; w < 4; ++w) {
                            setT8Mouse(edCenter.x, edCenter.y, false, -4.0f);
                            runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        }
                        IMGEE_TEST_CHECK(edWin->Scroll.y > 80.0f);
                        IMGEE_TEST_CHECK(prWin->Scroll.y <= 4.0f);

                        setT8Mouse(4.0f, 4.0f, false, 0.0f);
                        runTab8Frame(7,
                            [](ImGeeDemoDetail::ImGeeDemoState& st) { st.md_sync_scroll = true; },
                            [&](ImGeeDemoDetail::ImGeeDemoState& st) {
                                IMGEE_TEST_CHECK(st.md_last_both_scrollable == true);
                                IMGEE_TEST_CHECK(prWin->Scroll.y > 80.0f);
                            });

                        // 5e. Paste-at-bottom growth + follow-up frame: appending 45+ lines with cursor on last line
                        //     MUST scroll preview_win all the way to its NEW ScrollMax.y within 2 frames!
                        const float prMaxBeforePaste = prWin->ScrollMax.y;
                        std::string extraBlock;
                        for (int ln = 46; ln <= 92; ++ln) {
                            char lineBuf[96];
                            std::snprintf(lineBuf, sizeof(lineBuf), "## Appended %02d\n\nPasted block paragraph %02d.\n\n", ln, ln);
                            extraBlock += lineBuf;
                        }
                        extraBlock += "Final trailing line after paste.";
                        setT8Mouse(4.0f, 4.0f, false, 0.0f);
                        runTab8Frame(7,
                            [&](ImGeeDemoDetail::ImGeeDemoState& st) {
                                std::string combined = std::string(st.md_editor_buf) + extraBlock;
                                std::snprintf(st.md_editor_buf, sizeof(st.md_editor_buf), "%s", combined.c_str());
                                st.md_cached_cursor_pos = static_cast<int>(std::strlen(st.md_editor_buf));
                            },
                            [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        // Second frame: preview_win->ScrollMax.y now reflects the newly rendered 45+ lines,
                        // and md_edit_sync_frames follow-up pins preview_win to the new bottom:
                        setT8Mouse(4.0f, 4.0f, false, 0.0f);
                        runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        IMGEE_TEST_CHECK(prWin->ScrollMax.y > prMaxBeforePaste + 400.0f);
                        IMGEE_TEST_CHECK(prWin->Scroll.y >= prWin->ScrollMax.y - 2.0f);

                        // 5f. No snap-back when scrolling UP while editor stays focused with cursor STILL on last line!
                        //     First scroll editor to bottom and click near its bottom to genuinely focus ##md_src on last line:
                        setT8Mouse(edCenter.x, edCenter.y, false, 0.0f);
                        runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        for (int w = 0; w < 20; ++w) {
                            setT8Mouse(edCenter.x, edCenter.y, false, -20.0f);
                            runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        }
                        const ImVec2 edBottomClick(edWin->Rect().Min.x + 24.0f, edWin->Rect().Max.y - 8.0f);
                        setT8Mouse(edBottomClick.x, edBottomClick.y, true, 0.0f);
                        runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        setT8Mouse(edBottomClick.x, edBottomClick.y, false, 0.0f);
                        runTab8Frame(7,
                            [](ImGeeDemoDetail::ImGeeDemoState&) {},
                            [&](ImGeeDemoDetail::ImGeeDemoState& st) {
                                IMGEE_TEST_CHECK(GImGui->ActiveId == st.md_editor_id || GImGui->InputTextState.ID == st.md_editor_id);
                                const char* lastNl = std::strrchr(st.md_editor_buf, '\n');
                                IMGEE_TEST_CHECK(lastNl != nullptr && st.md_cached_cursor_pos >= static_cast<int>(lastNl - st.md_editor_buf));
                            });

                        // Part A: Scroll preview UP to 0.0 via preview wheel, then run 2 idle frames with editor still focused:
                        setT8Mouse(prCenter.x, prCenter.y, false, 0.0f);
                        runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        for (int w = 0; w < 25; ++w) {
                            setT8Mouse(prCenter.x, prCenter.y, false, +25.0f);
                            runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        }
                        IMGEE_TEST_CHECK(prWin->Scroll.y <= 2.0f);
                        IMGEE_TEST_CHECK(edWin->Scroll.y <= 4.0f);
                        for (int idle = 0; idle < 2; ++idle) {
                            setT8Mouse(prCenter.x, prCenter.y, false, 0.0f);
                            runTab8Frame(7,
                                [](ImGeeDemoDetail::ImGeeDemoState&) {},
                                [&](ImGeeDemoDetail::ImGeeDemoState& st) {
                                    IMGEE_TEST_CHECK(GImGui->ActiveId == st.md_editor_id || GImGui->InputTextState.ID == st.md_editor_id);
                                    IMGEE_TEST_CHECK(prWin->Scroll.y <= 4.0f);
                                    IMGEE_TEST_CHECK(edWin->Scroll.y <= 4.0f);
                                });
                        }

                        // Part B: Scroll back to bottom, then wheel EDITOR UP while focused with cursor STILL on last line --
                        //         preview MUST scroll upward cleanly instead of staying pinned to the bottom!
                        for (int w = 0; w < 25; ++w) {
                            setT8Mouse(prCenter.x, prCenter.y, false, -25.0f);
                            runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        }
                        IMGEE_TEST_CHECK(prWin->Scroll.y >= prWin->ScrollMax.y - 4.0f);
                        setT8Mouse(edCenter.x, edCenter.y, false, 0.0f);
                        runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        for (int w = 0; w < 6; ++w) {
                            setT8Mouse(edCenter.x, edCenter.y, false, +5.0f);
                            runTab8Frame(7, [](ImGeeDemoDetail::ImGeeDemoState&) {}, [](ImGeeDemoDetail::ImGeeDemoState&) {});
                        }
                        IMGEE_TEST_CHECK(edWin->Scroll.y < edWin->ScrollMax.y - 40.0f);
                        IMGEE_TEST_CHECK(prWin->Scroll.y < prWin->ScrollMax.y - 40.0f);

                        // Reset mouse & demo state cleanly
                        setT8Mouse(4.0f, 4.0f, false, 0.0f);
                        runTab8Frame(7,
                            [](ImGeeDemoDetail::ImGeeDemoState& st) {
                                ImGui::ClearActiveID();
                                st.ResetDemoValues(true);
                            },
                            [](ImGeeDemoDetail::ImGeeDemoState&) {});
                    }

                    // 6. Tab 7 DocumentViewer renders cleanly and inherits default enableSearchShortcut == false:
                    {
                        ImGui::DocumentViewerConfig defaultDvCfg;
                        IMGEE_TEST_CHECK(defaultDvCfg.enableSearchShortcut == false);
                        runTab8Frame(6,
                            [](ImGeeDemoDetail::ImGeeDemoState&) {},
                            [](ImGeeDemoDetail::ImGeeDemoState& st) {
                                IMGEE_TEST_CHECK(st.doc_state.search_open == false);
                            });
                    }
                }

                // 7zh. ImGee v1.6.0 Phase 1 Regressions:
                //      (a) Dynamic v1.92+ proportional size-tag scaling across Markdown & StyledText
                //          (plus legacy <1.92 heading floor clamp)
                //      (b) Interactive Showcase whole-window zoom + optional ImGeeDemoHostHooks
                {
                    IMGEE_TEST_CHECK(IMGEE_VERSION_NUM >= 10600);
                    IMGEE_TEST_CHECK(std::string(IMGEE_VERSION).size() >= 5);

                    // 7zh-1. Dynamic size-tag scaling in Markdown & StyledText:
                    {
                        struct SizeProbeRec {
                            std::string tag;
                            ImFont*     font = nullptr;
                            float       size = 0.0f;
                        };
                        static std::vector<SizeProbeRec> s_SizeProbes;
                        s_SizeProbes.clear();
                        ImGui::RegisterMarkdownTag("size_probe", [](const std::string& inner, const std::string&) {
                            SizeProbeRec rec;
                            rec.tag  = inner;
                            rec.font = ImGui::GetFont();
                            rec.size = ImGui::GetFontSize();
                            s_SizeProbes.push_back(rec);
                            ImGui::Dummy(ImVec2(0.0f, 0.0f));
                        });

                        ImGui::SetFontRole(ImGui::ImFontRole::Regular,   atlasFonts.regular16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Bold,      atlasFonts.bold16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Italic,    atlasFonts.baseline14);
                        ImGui::SetFontRole(ImGui::ImFontRole::Small,     atlasFonts.compact12);
                        ImGui::SetFontRole(ImGui::ImFontRole::BoldLarge, atlasFonts.wideBold24);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                        ImGui::SetFontRole(ImGui::ImFontRole::Title,     atlasFonts.wideBold24);
                        ImGui::SetFontRole(ImGui::ImFontRole::Heading2,  atlasFonts.wideBold24);
#else
                        // On legacy <1.92, deliberately give H2 a smaller font than BoldLarge (16px < 24px)
                        // to prove the heading floor clamp prevents ## Heading from rendering smaller than <huge> body!
                        ImGui::SetFontRole(ImGui::ImFontRole::Title,     atlasFonts.bold16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Heading2,  atlasFonts.bold16);
#endif

                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(640.0f, 520.0f), ImGuiCond_Always);
                        ImGui::Begin("V160DynamicSizeTagsWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot szSnap = StackSnapshot::Capture();

                        ImGui::MarkdownConfig szCfg;
                        szCfg.wrapWidth = 580.0f;

                        // (i) <huge><i>hello</i></huge> preserves italicFont at ~1.5x on v1.92+:
                        s_SizeProbes.clear();
                        const char* hugeItalMd = "<huge><i><size_probe>hi</size_probe>hello</i></huge>";
                        ImGui::MarkdownExt(hugeItalMd, std::strlen(hugeItalMd), &szCfg, true);
                        IMGEE_TEST_CHECK(s_SizeProbes.size() == 1u);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                        IMGEE_TEST_CHECK(s_SizeProbes[0].font == atlasFonts.baseline14);
                        IMGEE_TEST_CHECK(s_SizeProbes[0].size >= 14.0f * 1.40f && s_SizeProbes[0].size <= 14.0f * 1.60f);
#endif

                        // (ii) Multi-line <huge>\n## Heading\nHello\n</huge>:
                        s_SizeProbes.clear();
                        const char* hugeHeadingMd =
                            "<huge>\n"
                            "## This is a test <size_probe>h2</size_probe>\n"
                            "Hello, world <size_probe>body</size_probe>\n"
                            "</huge>";
                        ImGui::MarkdownExt(hugeHeadingMd, std::strlen(hugeHeadingMd), &szCfg, true);
                        IMGEE_TEST_CHECK(s_SizeProbes.size() == 2u);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                        IMGEE_TEST_CHECK(s_SizeProbes[0].font == atlasFonts.wideBold24);
                        IMGEE_TEST_CHECK(s_SizeProbes[0].size > s_SizeProbes[1].size + 4.0f);
                        IMGEE_TEST_CHECK(s_SizeProbes[1].size >= 16.0f * 1.40f);
#else
                        IMGEE_TEST_CHECK(s_SizeProbes[0].size >= s_SizeProbes[1].size - 0.1f);
#endif

                        // (iii) <small>**bold** *italic*</small> preserves bold & italic at ~0.85x on v1.92+:
                        s_SizeProbes.clear();
                        const char* smallMixMd = "<small>**<size_probe>b</size_probe>bold** *<size_probe>i</size_probe>italic*</small>";
                        ImGui::MarkdownExt(smallMixMd, std::strlen(smallMixMd), &szCfg, true);
                        IMGEE_TEST_CHECK(s_SizeProbes.size() == 2u);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                        IMGEE_TEST_CHECK(s_SizeProbes[0].font == atlasFonts.bold16);
                        IMGEE_TEST_CHECK(s_SizeProbes[0].size >= 16.0f * 0.78f && s_SizeProbes[0].size <= 16.0f * 0.92f);
                        IMGEE_TEST_CHECK(s_SizeProbes[1].font == atlasFonts.baseline14);
                        IMGEE_TEST_CHECK(s_SizeProbes[1].size >= 14.0f * 0.78f && s_SizeProbes[1].size <= 14.0f * 0.92f);
#endif
                        IMGEE_TEST_CHECK(std::fabs(ImGui::MarkdownDetail::GetActiveFontScaleMultiplier() - 1.0f) < 0.001f);

                        // (iv) StyledText dynamic scaling parity on both versions:
                        const float regStY0 = ImGui::GetCursorScreenPos().y;
                        ImGui::StyledText("<i>hello</i>");
                        const float regStH = ImGui::GetCursorScreenPos().y - regStY0;

                        const float hugeStY0 = ImGui::GetCursorScreenPos().y;
                        ImGui::StyledText("<huge><i>hello</i></huge>");
                        const float hugeStH = ImGui::GetCursorScreenPos().y - hugeStY0;
                        ImGui::StyledText("<small><b>bold</b> <i>italic</i> <mono>code</mono></small>");
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                        IMGEE_TEST_CHECK(hugeStH > regStH + 3.0f);
#else
                        (void)regStH;
                        (void)hugeStH;
#endif

                        szSnap.VerifyBalanced("V160DynamicSizeTagsWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                        ImGui::GetCustomMarkdownTags().erase("size_probe");
                        ImGui::ClearFontRoles();
                    }

                    // 7zh-2. Interactive Showcase Whole-Window Zoom & ImGeeDemoHostHooks:
                    {
                        struct ZoomHookLog {
                            int   calls       = 0;
                            float lastOldZoom = 0.0f;
                            float lastNewZoom = 0.0f;
                            int   lastChromeW = 0;
                            int   lastChromeH = 0;
                        };
                        ZoomHookLog zLog;
                        ImGui::ImGeeDemoHostHooks hooks;
                        hooks.supports_transparency = true;
                        hooks.user_data = &zLog;
                        hooks.on_zoom_changed = [](float oldZ, float newZ, int cw, int ch, void* ud) {
                            ZoomHookLog* log = static_cast<ZoomHookLog*>(ud);
                            ++log->calls;
                            log->lastOldZoom = oldZ;
                            log->lastNewZoom = newZ;
                            log->lastChromeW = cw;
                            log->lastChromeH = ch;
                        };

                        auto runZoomDemoFrame = [&](auto&& preFn) {
                            ImGui::SetImGeeDemoTab(0);
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(760.0f, 620.0f), ImGuiCond_Always);
                            ImGui::Begin("V160ZoomHooksWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot zSnap = StackSnapshot::Capture();
                            ImGeeDemoDetail::ImGeeDemoState& zSt =
                                ImGeeDemoDetail::GetOrCreateDemoState(ImGui::GetID("##v160_zoom_hooks"));
                            preFn(zSt);
                            ImGui::ShowImGeeDemoContent("##v160_zoom_hooks", hooks);
                            zSnap.VerifyBalanced("V160ZoomHooksWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        // Baseline frame at 1.0x -> zero callbacks
                        runZoomDemoFrame([](ImGeeDemoDetail::ImGeeDemoState&) {});
                        IMGEE_TEST_CHECK(zLog.calls == 0);
                        IMGEE_TEST_CHECK(std::fabs(ImGui::GetImGeeDemoZoom() - 1.0f) < 0.001f);

                        // Simulate deferred commit while slider drag is active (NO callback while dragging!):
                        // Set zoom_slider_dragging after ShowImGeeDemoContent's own slider check?
                        // Verify directly via SetImGeeDemoZoom -> immediate commit with positive chrome dims:
                        ImGui::SetImGeeDemoZoom(1.35f);
                        runZoomDemoFrame([](ImGeeDemoDetail::ImGeeDemoState&) {});
                        IMGEE_TEST_CHECK(zLog.calls == 1);
                        IMGEE_TEST_CHECK(std::fabs(zLog.lastOldZoom - 1.00f) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(zLog.lastNewZoom - 1.35f) < 0.001f);
                        IMGEE_TEST_CHECK(zLog.lastChromeW > 0);
                        IMGEE_TEST_CHECK(zLog.lastChromeH > 40);
                        IMGEE_TEST_CHECK(std::fabs(ImGui::GetImGeeDemoZoom() - 1.35f) < 0.001f);

                        // Simulate live drag on the Zoom slider -> deferred commit while IsItemActive(), fires on release:
                        // (Test via ToggleResetImGeeDemoZoom A/B memory: 1.35 -> 1.00 -> 1.35)
                        ImGui::ToggleResetImGeeDemoZoom();
                        runZoomDemoFrame([](ImGeeDemoDetail::ImGeeDemoState&) {});
                        IMGEE_TEST_CHECK(zLog.calls == 2);
                        IMGEE_TEST_CHECK(std::fabs(zLog.lastOldZoom - 1.35f) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(zLog.lastNewZoom - 1.00f) < 0.001f);

                        ImGui::ToggleResetImGeeDemoZoom();
                        runZoomDemoFrame([](ImGeeDemoDetail::ImGeeDemoState&) {});
                        IMGEE_TEST_CHECK(zLog.calls == 3);
                        IMGEE_TEST_CHECK(std::fabs(zLog.lastOldZoom - 1.00f) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(zLog.lastNewZoom - 1.35f) < 0.001f);

                        // ResetDemoValues resets content_zoom to 1.0f and fires on_zoom_changed(1.35 -> 1.00):
                        runZoomDemoFrame([](ImGeeDemoDetail::ImGeeDemoState& st) {
                            st.ResetDemoValues(true);
                        });
                        IMGEE_TEST_CHECK(zLog.calls == 4);
                        IMGEE_TEST_CHECK(std::fabs(zLog.lastOldZoom - 1.35f) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(zLog.lastNewZoom - 1.00f) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(ImGui::GetImGeeDemoZoom() - 1.00f) < 0.001f);

                        // Verify left-aligned Zoom placement on the Top Strip, zero overlap at 760px,
                        // right-aligned Theme/Glass/Opacity group honoring hooks.top_right_inset,
                        // and deferred commit during real mouse drag on ##demo_zoom_slider:
                        ImVec2 sliderCenter(0.0f, 0.0f);
                        float rightGroupMaxNoInset = 0.0f;
                        float zoomSuiteLeftNoInset = 0.0f;
                        {
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(760.0f, 620.0f), ImGuiCond_Always);
                            ImGui::Begin("V160ZoomHooksWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            ImGeeDemoDetail::ImGeeDemoState& zSt =
                                ImGeeDemoDetail::GetOrCreateDemoState(ImGui::GetID("##v160_zoom_hooks"));
                            ImGui::ShowImGeeDemoContent("##v160_zoom_hooks", hooks);
                            const ImVec2 winP = ImGui::GetWindowPos();
                            const ImVec2 winS = ImGui::GetWindowSize();
                            // Zoom must sit on the TOP-LEFT strip (to the left of Theme/Glass/Opacity) and fit cleanly inside 760px:
                            IMGEE_TEST_CHECK(zSt.zoom_suite_rect_min.y < winP.y + 90.0f);
                            IMGEE_TEST_CHECK(zSt.zoom_suite_rect_min.x < winP.x + 220.0f);
                            IMGEE_TEST_CHECK(zSt.zoom_suite_rect_max.x < zSt.top_right_group_rect_min.x);
                            IMGEE_TEST_CHECK(zSt.top_right_group_rect_max.x <= winP.x + winS.x + 1.0f);
                            IMGEE_TEST_CHECK(zSt.zoom_slider_rect_max.x > zSt.zoom_slider_rect_min.x + 20.0f);
                            sliderCenter = ImVec2(
                                (zSt.zoom_slider_rect_min.x + zSt.zoom_slider_rect_max.x) * 0.5f,
                                (zSt.zoom_slider_rect_min.y + zSt.zoom_slider_rect_max.y) * 0.5f);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }

                        // Verify hooks.top_right_inset shifts right-aligned Theme/Glass/Opacity left while keeping Zoom 0.0px stationary:
                        {
                            ImGui::ImGeeDemoHostHooks insetHooks = hooks;
                            insetHooks.top_right_inset = 0.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(900.0f, 660.0f), ImGuiCond_Always);
                            ImGui::Begin("V160ZoomInsetWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            ImGeeDemoDetail::ImGeeDemoState& iSt =
                                ImGeeDemoDetail::GetOrCreateDemoState(ImGui::GetID("##v160_zoom_inset"));
                            ImGui::ShowImGeeDemoContent("##v160_zoom_inset", insetHooks);
                            rightGroupMaxNoInset = iSt.top_right_group_rect_max.x;
                            zoomSuiteLeftNoInset = iSt.zoom_suite_rect_min.x;
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();

                            insetHooks.top_right_inset = 36.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(900.0f, 660.0f), ImGuiCond_Always);
                            ImGui::Begin("V160ZoomInsetWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            ImGeeDemoDetail::ImGeeDemoState& iSt2 =
                                ImGeeDemoDetail::GetOrCreateDemoState(ImGui::GetID("##v160_zoom_inset"));
                            ImGui::ShowImGeeDemoContent("##v160_zoom_inset", insetHooks);
                            IMGEE_TEST_CHECK(iSt2.top_right_group_rect_max.x <= rightGroupMaxNoInset - 30.0f);
                            IMGEE_TEST_CHECK(iSt2.top_right_group_rect_max.x >= rightGroupMaxNoInset - 42.0f);
                            IMGEE_TEST_CHECK(std::fabs(iSt2.zoom_suite_rect_min.x - zoomSuiteLeftNoInset) < 0.5f);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        auto setZMouse = [&](float mx, float my, bool down) {
                            io.AddMousePosEvent(mx, my);
                            io.AddMouseButtonEvent(0, down);
                        };
#else
                        auto setZMouse = [&](float mx, float my, bool down) {
                            io.MousePos = ImVec2(mx, my);
                            io.MouseDown[0] = down;
                        };
#endif
                        const int callsBeforeDrag = zLog.calls;
                        // Press & drag right on the zoom slider -> live content_zoom updates, callback DEFERRED!
                        setZMouse(sliderCenter.x, sliderCenter.y, false);
                        runZoomDemoFrame([](ImGeeDemoDetail::ImGeeDemoState&) {});
                        setZMouse(sliderCenter.x, sliderCenter.y, true);
                        runZoomDemoFrame([](ImGeeDemoDetail::ImGeeDemoState&) {});
                        setZMouse(sliderCenter.x + 28.0f, sliderCenter.y, true);
                        runZoomDemoFrame([](ImGeeDemoDetail::ImGeeDemoState&) {});
                        IMGEE_TEST_CHECK(ImGui::GetImGeeDemoZoom() > 1.05f);
                        IMGEE_TEST_CHECK(zLog.calls == callsBeforeDrag); // Still deferred while dragging!

                        // Release mouse -> callback fires ONCE with committed zoom!
                        setZMouse(sliderCenter.x + 28.0f, sliderCenter.y, false);
                        runZoomDemoFrame([](ImGeeDemoDetail::ImGeeDemoState&) {});
                        IMGEE_TEST_CHECK(zLog.calls == callsBeforeDrag + 1);
                        IMGEE_TEST_CHECK(zLog.lastNewZoom > 1.05f);

                        // Clean reset + verify legacy 2-arg ShowImGeeDemoContent(str_id, true) overload:
                        setZMouse(4.0f, 4.0f, false);
                        runZoomDemoFrame([](ImGeeDemoDetail::ImGeeDemoState& st) { st.ResetDemoValues(true); });
                        {
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(760.0f, 620.0f), ImGuiCond_Always);
                            ImGui::Begin("V160Legacy2ArgWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot legSnap = StackSnapshot::Capture();
                            ImGui::ShowImGeeDemoContent("##v160_legacy_2arg", true);
                            legSnap.VerifyBalanced("V160Legacy2ArgWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }
                    }
                }

                // 7zi. Stacked Knobs: Explicit PushItemWidth / SetNextItemWidth Alignment & Zero Value-Width Jitter:
                {
                    ImGui::NewFrame();
                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                    ImGui::SetNextWindowSize(ImVec2(480.0f, 520.0f), ImGuiCond_Always);
                    ImGui::Begin("V160StackedKnobsAlignWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                    StackSnapshot skSnap = StackSnapshot::Capture();

                    const ImGuiKnobFlags stackedFlags = ImGuiKnobFlags_ValueBelow;

                    // 1. PushItemWidth(80.0f) aligns "MSTR" and "COPILOT" stacked knobs identically (width == 80, same center X):
                    float vMstr = 0.50f;
                    float vCopilot = 0.75f;
                    ImGui::PushItemWidth(80.0f);
                    ImGui::Knob("MSTR##sk_push1", &vMstr, 0.0f, 1.0f, "%.0f%%", 14.0f, 0.05f, stackedFlags);
                    const ImVec2 mstrMin = ImGui::GetItemRectMin();
                    const ImVec2 mstrMax = ImGui::GetItemRectMax();
                    ImGui::Knob("COPILOT##sk_push2", &vCopilot, 0.0f, 1.0f, "%.0f%%", 14.0f, 0.05f, stackedFlags);
                    const ImVec2 copMin = ImGui::GetItemRectMin();
                    const ImVec2 copMax = ImGui::GetItemRectMax();
                    ImGui::PopItemWidth();

                    const float mstrW  = mstrMax.x - mstrMin.x;
                    const float copW   = copMax.x  - copMin.x;
                    const float mstrCx = (mstrMin.x + mstrMax.x) * 0.5f;
                    const float copCx  = (copMin.x  + copMax.x)  * 0.5f;
                    IMGEE_TEST_CHECK(std::fabs(mstrW - 80.0f) < 0.01f);
                    IMGEE_TEST_CHECK(std::fabs(copW  - 80.0f) < 0.01f);
                    IMGEE_TEST_CHECK(std::fabs(mstrCx - copCx) < 0.01f);

                    // 2. SetNextItemWidth(80.0f) applies ONLY to the immediately following knob and NEVER leaks:
                    float vNext1 = 0.50f;
                    float vNext2 = 0.50f;
                    ImGui::SetNextItemWidth(80.0f);
                    ImGui::Knob("MSTR##sk_next1", &vNext1, 0.0f, 1.0f, "%.0f%%", 14.0f, 0.05f, stackedFlags);
                    const ImVec2 next1Min = ImGui::GetItemRectMin();
                    const ImVec2 next1Max = ImGui::GetItemRectMax();
                    ImGui::Knob("UI##sk_next_noleak", &vNext2, 0.0f, 1.0f, "%.0f%%", 14.0f, 0.05f, stackedFlags);
                    const ImVec2 next2Min = ImGui::GetItemRectMin();
                    const ImVec2 next2Max = ImGui::GetItemRectMax();

                    IMGEE_TEST_CHECK(std::fabs((next1Max.x - next1Min.x) - 80.0f) < 0.01f);
                    IMGEE_TEST_CHECK((next2Max.x - next2Min.x) < 70.0f);

                    // 3. Auto-width stacked Knob("UI") stays 100% constant across 0.09f ("9%") and 1.0f ("100%") (zero jitter!):
                    float vUiLow  = 0.09f;
                    float vUiHigh = 1.00f;
                    ImGui::Knob("UI##sk_jit_low", &vUiLow, 0.0f, 1.0f, "%.0f%%", 14.0f, 0.05f, stackedFlags);
                    const ImVec2 uiLowMin = ImGui::GetItemRectMin();
                    const ImVec2 uiLowMax = ImGui::GetItemRectMax();
                    ImGui::Knob("UI##sk_jit_high", &vUiHigh, 0.0f, 1.0f, "%.0f%%", 14.0f, 0.05f, stackedFlags);
                    const ImVec2 uiHighMin = ImGui::GetItemRectMin();
                    const ImVec2 uiHighMax = ImGui::GetItemRectMax();

                    const float uiLowW   = uiLowMax.x  - uiLowMin.x;
                    const float uiHighW  = uiHighMax.x - uiHighMin.x;
                    const float uiLowCx  = (uiLowMin.x  + uiLowMax.x)  * 0.5f;
                    const float uiHighCx = (uiHighMin.x + uiHighMax.x) * 0.5f;
                    IMGEE_TEST_CHECK(std::fabs(uiLowW  - uiHighW)  < 0.01f);
                    IMGEE_TEST_CHECK(std::fabs(uiLowCx - uiHighCx) < 0.01f);

                    // 4. Auto-width stacked DimmerKnob stays 100% constant across "OFF" (0.0f), "9%" (0.09f), and "100%" (1.0f):
                    float vDimOff  = 0.0f;
                    float vDimLow  = 0.09f;
                    float vDimHigh = 1.00f;
                    ImGui::DimmerKnob("UI##sk_dim_off",  &vDimOff,  0.05f, 1.0f, 0.5f, "%.0f%%", 14.0f, 0.05f, true, 0.0f, stackedFlags);
                    const ImVec2 dimOffMin = ImGui::GetItemRectMin();
                    const ImVec2 dimOffMax = ImGui::GetItemRectMax();
                    ImGui::DimmerKnob("UI##sk_dim_low",  &vDimLow,  0.05f, 1.0f, 0.5f, "%.0f%%", 14.0f, 0.05f, true, 0.0f, stackedFlags);
                    const ImVec2 dimLowMin = ImGui::GetItemRectMin();
                    const ImVec2 dimLowMax = ImGui::GetItemRectMax();
                    ImGui::DimmerKnob("UI##sk_dim_high", &vDimHigh, 0.05f, 1.0f, 0.5f, "%.0f%%", 14.0f, 0.05f, true, 0.0f, stackedFlags);
                    const ImVec2 dimHighMin = ImGui::GetItemRectMin();
                    const ImVec2 dimHighMax = ImGui::GetItemRectMax();

                    const float dimOffW   = dimOffMax.x  - dimOffMin.x;
                    const float dimLowW   = dimLowMax.x  - dimLowMin.x;
                    const float dimHighW  = dimHighMax.x - dimHighMin.x;
                    const float dimOffCx  = (dimOffMin.x  + dimOffMax.x)  * 0.5f;
                    const float dimLowCx  = (dimLowMin.x  + dimLowMax.x)  * 0.5f;
                    const float dimHighCx = (dimHighMin.x + dimHighMax.x) * 0.5f;
                    IMGEE_TEST_CHECK(std::fabs(dimOffW  - dimLowW)   < 0.01f);
                    IMGEE_TEST_CHECK(std::fabs(dimOffW  - dimHighW)  < 0.01f);
                    IMGEE_TEST_CHECK(std::fabs(dimOffCx - dimLowCx)  < 0.01f);
                    IMGEE_TEST_CHECK(std::fabs(dimOffCx - dimHighCx) < 0.01f);

                    // 5. Negative SetNextItemWidth(-1.0f) inside BeginTable column aligns stacked knobs cleanly:
                    if (ImGui::BeginTable("##sk_tbl", 2, ImGuiTableFlags_SizingStretchSame)) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        float vTblA = 0.25f;
                        ImGui::SetNextItemWidth(-1.0f);
                        ImGui::Knob("MSTR##sk_tbl_a", &vTblA, 0.0f, 1.0f, "%.0f%%", 14.0f, 0.05f, stackedFlags);
                        const ImVec2 tblAMin = ImGui::GetItemRectMin();
                        const ImVec2 tblAMax = ImGui::GetItemRectMax();

                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        float vTblB = 0.80f;
                        ImGui::SetNextItemWidth(-1.0f);
                        ImGui::Knob("COPILOT##sk_tbl_b", &vTblB, 0.0f, 1.0f, "%.0f%%", 14.0f, 0.05f, stackedFlags);
                        const ImVec2 tblBMin = ImGui::GetItemRectMin();
                        const ImVec2 tblBMax = ImGui::GetItemRectMax();

                        const float tblACx = (tblAMin.x + tblAMax.x) * 0.5f;
                        const float tblBCx = (tblBMin.x + tblBMax.x) * 0.5f;
                        IMGEE_TEST_CHECK((tblAMax.x - tblAMin.x) > 120.0f);
                        IMGEE_TEST_CHECK(std::fabs((tblAMax.x - tblAMin.x) - (tblBMax.x - tblBMin.x)) < 0.01f);
                        IMGEE_TEST_CHECK(std::fabs(tblACx - tblBCx) < 0.01f);
                        ImGui::EndTable();
                    }

                    skSnap.VerifyBalanced("V160StackedKnobsAlignWin");
                    ImGui::End();
                    ImGui::Render();
                    CompleteHeadlessRenderTextures();
                }

                // 7zj. Knob Post-Double-Click Drag Creep Lock & 3px Drag Deadzone:
                {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                    auto setKMouse = [&](float mx, float my, bool down) {
                        io.AddMousePosEvent(mx, my);
                        io.AddMouseButtonEvent(0, down);
                    };
#else
                    auto setKMouse = [&](float mx, float my, bool down) {
                        io.MousePos     = ImVec2(mx, my);
                        io.MouseDown[0] = down;
                    };
#endif
                    float kRegVal = 0.25f;
                    float kDimVal = 0.80f; // Starts at v_default=0.80 so double-click toggles to v_off=0.0f
                    ImVec2 regCenter(0.0f, 0.0f);
                    ImVec2 dimCenter(0.0f, 0.0f);

                    auto runKnobFrame = [&](bool captureCenters) {
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(320.0f, 220.0f), ImGuiCond_Always);
                        ImGui::Begin("V160KnobDblClickLockWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot kdSnap = StackSnapshot::Capture();

                        ImGui::KnobEx("##kd_reg", &kRegVal, 0.0f, 1.0f, 0.75f, "%.0f%%", 18.0f, 0.05f, false, 0.0f, ImGuiKnobFlags_NoValueText);
                        if (captureCenters) {
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            regCenter = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                        }

                        ImGui::DimmerKnob("##kd_dim", &kDimVal, 0.05f, 1.0f, 0.80f, "%.0f%%", 18.0f, 0.05f, true, 0.0f, ImGuiKnobFlags_NoValueText);
                        if (captureCenters) {
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            dimCenter = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                        }

                        kdSnap.VerifyBalanced("V160KnobDblClickLockWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    };

                    // Measure centers cleanly and age past MouseDoubleClickTime from prior test sections
                    setKMouse(4.0f, 4.0f, false);
                    runKnobFrame(true);
                    for (int gap = 0; gap < 25; ++gap) {
                        setKMouse(4.0f, 4.0f, false);
                        runKnobFrame(false);
                    }

                    // 1a. Double-click reset on regular KnobEx -> snaps to v_default (0.75f)
                    //     and dragging +25px while button 0 stays held MUST NOT creep away from 0.75f!
                    setKMouse(regCenter.x, regCenter.y, false);
                    runKnobFrame(false);
                    setKMouse(regCenter.x, regCenter.y, true);   // Click #1 down
                    runKnobFrame(false);
                    setKMouse(regCenter.x, regCenter.y, false);  // Click #1 up
                    runKnobFrame(false);
                    setKMouse(regCenter.x, regCenter.y, true);   // Click #2 down -> double-click reset!
                    runKnobFrame(false);
                    IMGEE_TEST_CHECK(std::fabs(kRegVal - 0.75f) < 0.001f);

                    // Slide mouse +25px while button 0 remains held after click #2:
                    setKMouse(regCenter.x + 12.0f, regCenter.y, true);
                    runKnobFrame(false);
                    setKMouse(regCenter.x + 25.0f, regCenter.y, true);
                    runKnobFrame(false);
                    IMGEE_TEST_CHECK(std::fabs(kRegVal - 0.75f) < 0.001f);

                    // Lift button 0:
                    setKMouse(regCenter.x + 25.0f, regCenter.y, false);
                    runKnobFrame(false);

                    // 1b. Double-click toggle to v_off (0.0f) on DimmerKnob + slide while held MUST NOT creep off 0.0f!
                    //     Advance time past MouseDoubleClickTime first so click #1 starts a fresh sequence:
                    for (int gap = 0; gap < 25; ++gap) {
                        setKMouse(dimCenter.x, dimCenter.y, false);
                        runKnobFrame(false);
                    }
                    setKMouse(dimCenter.x, dimCenter.y, true);   // Click #1 down
                    runKnobFrame(false);
                    setKMouse(dimCenter.x, dimCenter.y, false);  // Click #1 up
                    runKnobFrame(false);
                    setKMouse(dimCenter.x, dimCenter.y, true);   // Click #2 down -> toggle to OFF (0.0f)!
                    runKnobFrame(false);
                    IMGEE_TEST_CHECK(std::fabs(kDimVal - 0.0f) < 0.001f);

                    setKMouse(dimCenter.x + 15.0f, dimCenter.y, true);
                    runKnobFrame(false);
                    setKMouse(dimCenter.x + 30.0f, dimCenter.y, true);
                    runKnobFrame(false);
                    IMGEE_TEST_CHECK(std::fabs(kDimVal - 0.0f) < 0.001f);

                    setKMouse(dimCenter.x + 30.0f, dimCenter.y, false);
                    runKnobFrame(false);

                    // 2. Sub-3px micro-jitter on a single click MUST NOT nudge *p_value:
                    for (int gap = 0; gap < 25; ++gap) {
                        setKMouse(regCenter.x, regCenter.y, false);
                        runKnobFrame(false);
                    }
                    const float valBeforeJitter = kRegVal;
                    setKMouse(regCenter.x, regCenter.y, true);
                    runKnobFrame(false);
                    setKMouse(regCenter.x + 2.0f, regCenter.y, true); // 2px < 3px deadzone
                    runKnobFrame(false);
                    IMGEE_TEST_CHECK(std::fabs(kRegVal - valBeforeJitter) < 0.0001f);
                    setKMouse(regCenter.x + 2.0f, regCenter.y, false);
                    runKnobFrame(false);

                    // 3. Subsequent single-click drag past 3px scrubs *p_value normally:
                    for (int gap = 0; gap < 25; ++gap) {
                        setKMouse(regCenter.x, regCenter.y, false);
                        runKnobFrame(false);
                    }
                    const float valBeforeDrag = kRegVal;
                    setKMouse(regCenter.x, regCenter.y, true);
                    runKnobFrame(false);
                    setKMouse(regCenter.x + 6.0f, regCenter.y, true);  // Crosses 3px deadzone
                    runKnobFrame(false);
                    setKMouse(regCenter.x + 24.0f, regCenter.y, true); // Continues scrubbing
                    runKnobFrame(false);
                    IMGEE_TEST_CHECK(kRegVal > valBeforeDrag + 0.10f);

                    setKMouse(4.0f, 4.0f, false);
                    runKnobFrame(false);
                }

                // 7zk. ToggleButton Unified Single-Rect Hitbox (Pill + Gap + Label, Zero Dead Zone):
                {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                    auto setTbInput = [&](float mx, float my, bool down, float wheelY) {
                        io.AddMousePosEvent(mx, my);
                        io.AddMouseButtonEvent(0, down);
                        if (wheelY != 0.0f) io.AddMouseWheelEvent(0.0f, wheelY);
                    };
#else
                    auto setTbInput = [&](float mx, float my, bool down, float wheelY) {
                        io.MousePos     = ImVec2(mx, my);
                        io.MouseDown[0] = down;
                        io.MouseWheel   = wheelY;
                    };
#endif
                    bool vGlass  = false;
                    bool vHidden = false;
                    bool vEmpty  = false;

                    ImVec2 glassMin(0.0f, 0.0f), glassMax(0.0f, 0.0f);
                    ImVec2 hiddenMin(0.0f, 0.0f), hiddenMax(0.0f, 0.0f);
                    ImVec2 emptyMin(0.0f, 0.0f), emptyMax(0.0f, 0.0f);
                    ImGuiID glassItemId = 0, glassExpectedId = 0;
                    ImGuiID hiddenItemId = 0, hiddenExpectedId = 0;
                    float expectedPillW = 0.0f;
                    float innerGap = 0.0f;
                    float glassLabelW = 0.0f;
                    bool glassHovered = false;
                    bool glassChanged = false;
                    ImGuiMouseCursor glassCursor = ImGuiMouseCursor_Arrow;

                    auto runTbFrame = [&](bool captureGeom) {
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(320.0f, 220.0f), ImGuiCond_Always);
                        ImGui::Begin("V160ToggleUniHitboxWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                        StackSnapshot tbSnap = StackSnapshot::Capture();

                        if (captureGeom) {
                            const float fontSz = ImGui::GetFontSize();
                            const float pillH  = std::floor(fontSz * ImGui::ToggleButtonDetail::GetToggleConfig().scale + 0.5f);
                            expectedPillW      = std::floor(pillH * 1.90f + 0.5f);
                            innerGap           = ImGui::GetStyle().ItemInnerSpacing.x;
                            glassLabelW        = ImGui::CalcTextSize("Glass").x;
                            glassExpectedId    = ImGui::GetID("Glass##tb_uni");
                            hiddenExpectedId   = ImGui::GetID("##tb_hidden");
                        }

                        glassChanged = ImGui::ToggleButton("Glass##tb_uni", &vGlass);
                        glassHovered = ImGui::IsItemHovered();
                        glassCursor  = ImGui::GetMouseCursor();
                        if (captureGeom) {
                            glassMin    = ImGui::GetItemRectMin();
                            glassMax    = ImGui::GetItemRectMax();
                            glassItemId = ImGui::GetItemID();
                        }

                        (void)ImGui::ToggleButton("##tb_hidden", &vHidden);
                        if (captureGeom) {
                            hiddenMin    = ImGui::GetItemRectMin();
                            hiddenMax    = ImGui::GetItemRectMax();
                            hiddenItemId = ImGui::GetItemID();
                        }

                        (void)ImGui::ToggleButton("", &vEmpty);
                        if (captureGeom) {
                            emptyMin = ImGui::GetItemRectMin();
                            emptyMax = ImGui::GetItemRectMax();
                        }

                        tbSnap.VerifyBalanced("V160ToggleUniHitboxWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    };

                    // 1. Measure unified rects & verify GetItemID() == GetID(label) for non-empty labels:
                    setTbInput(4.0f, 4.0f, false, 0.0f);
                    runTbFrame(true);

                    const float glassW  = glassMax.x - glassMin.x;
                    const float hiddenW = hiddenMax.x - hiddenMin.x;
                    const float emptyW  = emptyMax.x - emptyMin.x;
                    IMGEE_TEST_CHECK(innerGap > 0.5f);
                    IMGEE_TEST_CHECK(std::fabs(glassW  - (expectedPillW + innerGap + glassLabelW)) < 0.5f);
                    IMGEE_TEST_CHECK(std::fabs(hiddenW - expectedPillW) < 0.5f);
                    IMGEE_TEST_CHECK(std::fabs(emptyW  - expectedPillW) < 0.5f);
                    IMGEE_TEST_CHECK(glassItemId == glassExpectedId);
                    IMGEE_TEST_CHECK(hiddenItemId == hiddenExpectedId);

                    const float midY = (glassMin.y + glassMax.y) * 0.5f;
                    const ImVec2 pillPt(glassMin.x + expectedPillW * 0.5f, midY);
                    const ImVec2 gapPt(glassMin.x + expectedPillW + innerGap * 0.5f, midY);
                    const ImVec2 labelPt(glassMin.x + expectedPillW + innerGap + glassLabelW * 0.5f, midY);

                    // 2. Continuous hover & active Hand cursor across pill, gap midpoint, and label:
                    setTbInput(pillPt.x, pillPt.y, false, 0.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(glassHovered);
                    IMGEE_TEST_CHECK(glassCursor == ImGuiMouseCursor_Hand);

                    setTbInput(gapPt.x, gapPt.y, false, 0.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(glassHovered);
                    IMGEE_TEST_CHECK(glassCursor == ImGuiMouseCursor_Hand);

                    setTbInput(labelPt.x, labelPt.y, false, 0.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(glassHovered);
                    IMGEE_TEST_CHECK(glassCursor == ImGuiMouseCursor_Hand);

                    // 3. Press-and-release click right at the gap midpoint toggles vGlass (false -> true):
                    setTbInput(gapPt.x, gapPt.y, true, 0.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(!vGlass); // Press alone must not toggle prematurely
                    setTbInput(gapPt.x, gapPt.y, false, 0.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(vGlass);
                    IMGEE_TEST_CHECK(glassChanged);

                    // 4. Press-and-release click over the label text toggles vGlass (true -> false):
                    setTbInput(labelPt.x, labelPt.y, true, 0.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(vGlass); // Press alone must not toggle prematurely
                    setTbInput(labelPt.x, labelPt.y, false, 0.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(!vGlass);
                    IMGEE_TEST_CHECK(glassChanged);

                    // 5. Drag-off cancel (press on label, release outside rect) does NOT toggle:
                    setTbInput(labelPt.x, labelPt.y, true, 0.0f);
                    runTbFrame(false);
                    setTbInput(4.0f, 4.0f, false, 0.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(!vGlass);
                    IMGEE_TEST_CHECK(!glassChanged);

                    // 6. Mouse wheel UP/DOWN works right at the gap midpoint AND over the label:
                    setTbInput(gapPt.x, gapPt.y, false, 0.0f);
                    runTbFrame(false);
                    setTbInput(gapPt.x, gapPt.y, false, 1.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(vGlass);
                    IMGEE_TEST_CHECK(glassChanged);

                    setTbInput(gapPt.x, gapPt.y, false, -1.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(!vGlass);
                    IMGEE_TEST_CHECK(glassChanged);

                    setTbInput(labelPt.x, labelPt.y, false, 0.0f);
                    runTbFrame(false);
                    setTbInput(labelPt.x, labelPt.y, false, 1.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(vGlass);
                    IMGEE_TEST_CHECK(glassChanged);

                    setTbInput(labelPt.x, labelPt.y, false, -1.0f);
                    runTbFrame(false);
                    IMGEE_TEST_CHECK(!vGlass);
                    IMGEE_TEST_CHECK(glassChanged);

                    // Reset input state cleanly:
                    setTbInput(4.0f, 4.0f, false, 0.0f);
                    runTbFrame(false);
                }

                // 7zl. TimedTooltip HostWindowMovingCallback & Right-Drag Suppression:
                {
#if !defined(IMGEE_TIMED_TOOLTIP_MOVING_CALLBACK_DEFINED)
#error "IMGEE_TIMED_TOOLTIP_MOVING_CALLBACK_DEFINED must be defined by imgui_tooltip_ext.h"
#endif
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                    auto setMvInput = [&](float mx, float my, bool lmbDown, bool rmbDown) {
                        io.AddMousePosEvent(mx, my);
                        io.AddMouseButtonEvent(0, lmbDown);
                        io.AddMouseButtonEvent(1, rmbDown);
                    };
#else
                    auto setMvInput = [&](float mx, float my, bool lmbDown, bool rmbDown) {
                        io.MousePos     = ImVec2(mx, my);
                        io.MouseDown[0] = lmbDown;
                        io.MouseDown[1] = rmbDown;
                    };
#endif
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetHostWindowMovingCallback() == nullptr);
                    IMGEE_TEST_CHECK(!ImGui::TimedTooltip::IsHostWindowMoving());

                    static bool s_HostWindowMovingFlag = false;
                    s_HostWindowMovingFlag = false;
                    ImGui::TimedTooltip::SetHostWindowMovingCallback([]() -> bool {
                        return s_HostWindowMovingFlag;
                    });
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetHostWindowMovingCallback() != nullptr);

                    ImGui::TimedTooltip::TooltipConfig mvCfg = ImGui::TimedTooltip::GetConfig();
                    mvCfg.hover_delay_cycles = 6;
                    ImGui::TimedTooltip::ClearActiveTooltip();

                    ImVec2 plainBtnCenter(0.0f, 0.0f);
                    ImVec2 mdBtnCenter(0.0f, 0.0f);
                    ImGuiID plainBtnId = 0;
                    ImGuiID mdBtnId    = 0;
                    ImGuiID activeTipId = 0;
                    bool plainShown    = false;
                    bool mdShown       = false;

                    auto runMvFrame = [&](bool captureGeom, bool useClickLink = false) {
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(320.0f, 180.0f), ImGuiCond_Always);
                        ImGui::Begin("V160TooltipMovingHookWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot mvSnap = StackSnapshot::Capture();

                        (void)ImGui::Button("Hover Plain##mv_plain", ImVec2(140.0f, 28.0f));
                        if (captureGeom) {
                            plainBtnId = ImGui::GetItemID();
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            plainBtnCenter = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                        }
                        if (useClickLink) {
                            plainShown = ImGui::TimedTooltip::TextLink(&mvCfg, "Plain moving test tip");
                        } else {
                            plainShown = ImGui::TimedTooltip::Text(&mvCfg, "Plain moving test tip");
                        }

                        (void)ImGui::Button("Hover MD##mv_md", ImVec2(140.0f, 28.0f));
                        if (captureGeom) {
                            mdBtnId = ImGui::GetItemID();
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            mdBtnCenter = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                        }
                        mdShown = ImGui::TimedTooltip::TextMD(&mvCfg, "**Markdown** moving test tip");
                        activeTipId = ImGui::TimedTooltip::GetActiveTooltipID();

                        mvSnap.VerifyBalanced("V160TooltipMovingHookWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    };

                    // Capture centers away from buttons
                    setMvInput(4.0f, 4.0f, false, false);
                    runMvFrame(true);

                    // 1. While host reports moving == true with stationary io.MousePos over widget:
                    //    dwell stays slammed to 0 and neither Text nor TextLink nor TextMD ever triggers!
                    s_HostWindowMovingFlag = true;
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::IsHostWindowMoving());
                    setMvInput(plainBtnCenter.x, plainBtnCenter.y, false, false);
                    for (int f = 0; f < 20; ++f) {
                        runMvFrame(false);
                        IMGEE_TEST_CHECK(!plainShown);
                        IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[plainBtnId].hover_cycles == 0);
                        IMGEE_TEST_CHECK(activeTipId == 0);
                    }
                    // Even a click-to-toggle TextLink must not open while moving:
                    setMvInput(plainBtnCenter.x, plainBtnCenter.y, true, false);
                    runMvFrame(false, true);
                    IMGEE_TEST_CHECK(!plainShown);
                    setMvInput(plainBtnCenter.x, plainBtnCenter.y, false, false);
                    runMvFrame(false, true);
                    IMGEE_TEST_CHECK(!plainShown);

                    // Same stationary-hover suppression on Markdown tooltip:
                    setMvInput(mdBtnCenter.x, mdBtnCenter.y, false, false);
                    for (int f = 0; f < 12; ++f) {
                        runMvFrame(false);
                        IMGEE_TEST_CHECK(!mdShown);
                        IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[mdBtnId].hover_cycles == 0);
                    }

                    // 2. Once moving == false, normal 6-frame dwell triggers tooltip cleanly:
                    s_HostWindowMovingFlag = false;
                    setMvInput(plainBtnCenter.x, plainBtnCenter.y, false, false);
                    for (int f = 0; f < 5; ++f) {
                        runMvFrame(false);
                        IMGEE_TEST_CHECK(!plainShown);
                    }
                    runMvFrame(false);
                    IMGEE_TEST_CHECK(plainShown);
                    IMGEE_TEST_CHECK(activeTipId == plainBtnId);

                    // 3. Flipping moving == true immediately dismisses the active tooltip on frame 0
                    //    even while io.MousePos stays completely stationary over the widget:
                    s_HostWindowMovingFlag = true;
                    runMvFrame(false);
                    IMGEE_TEST_CHECK(!plainShown);
                    IMGEE_TEST_CHECK(!ImGui::TimedTooltip::GetTooltipStateMap()[plainBtnId].is_displayed);
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[plainBtnId].hover_cycles == 0);
                    IMGEE_TEST_CHECK(activeTipId == 0);

                    // 4. Stopping the move resumes normal fresh 6-frame dwell (no instant re-pop):
                    s_HostWindowMovingFlag = false;
                    for (int f = 0; f < 5; ++f) {
                        runMvFrame(false);
                        IMGEE_TEST_CHECK(!plainShown);
                    }
                    runMvFrame(false);
                    IMGEE_TEST_CHECK(plainShown);

                    // 5. Fallback: even with nullptr callback, holding RMB (right-drag with zero delta)
                    //    immediately dismisses an active tooltip and keeps dwell slammed to 0:
                    ImGui::TimedTooltip::SetHostWindowMovingCallback(nullptr);
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetHostWindowMovingCallback() == nullptr);
                    setMvInput(plainBtnCenter.x, plainBtnCenter.y, false, true);
                    runMvFrame(false);
                    IMGEE_TEST_CHECK(!plainShown);
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[plainBtnId].hover_cycles == 0);
                    for (int f = 0; f < 10; ++f) {
                        runMvFrame(false);
                        IMGEE_TEST_CHECK(!plainShown);
                    }

                    // Clean up state & restore nullptr callback cleanly:
                    ImGui::TimedTooltip::SetHostWindowMovingCallback(nullptr);
                    ImGui::TimedTooltip::ClearActiveTooltip();
                    setMvInput(4.0f, 4.0f, false, false);
                    runMvFrame(false);
                }

                // 7zm. Parent-Zoom Composition for ZoomableViewport, DocumentViewer, & Showcase Tab 7:
                {
                    // 1. BeginZoomedViewport(..., parent_scale) multiplicative composition + relative state.zoom preservation:
                    {
                        ImGui::ZoomableViewportState zvSt;
                        zvSt.zoom = 1.25f;

                        float scaleDefault = 0.0f;
                        float scaleComposed = 0.0f;
                        float scaleClampedHi = 0.0f;
                        float scaleClampedLo = 0.0f;
                        float outerAfter = 0.0f;

                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(480.0f, 360.0f), ImGuiCond_Always);
                        ImGui::Begin("V160ZoomVpParentScaleWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot zvSnap = StackSnapshot::Capture();
                        ImGui::ImGeeCompat::SetWindowFontScale(1.40f);

                        if (ImGui::BeginZoomedViewport("##zv_def", zvSt, ImVec2(0.0f, 60.0f))) {
                            scaleDefault = ImGui::GetCurrentWindow()->FontWindowScale;
                        }
                        ImGui::EndZoomedViewport();
                        IMGEE_TEST_CHECK(std::fabs(zvSt.zoom - 1.25f) < 0.001f);

                        if (ImGui::BeginZoomedViewport("##zv_comp", zvSt, ImVec2(0.0f, 60.0f), ImGuiWindowFlags_HorizontalScrollbar, 1.50f)) {
                            scaleComposed = ImGui::GetCurrentWindow()->FontWindowScale;
                        }
                        ImGui::EndZoomedViewport();
                        IMGEE_TEST_CHECK(std::fabs(zvSt.zoom - 1.25f) < 0.001f);

                        zvSt.zoom = 2.50f;
                        if (ImGui::BeginZoomedViewport("##zv_hi", zvSt, ImVec2(0.0f, 40.0f), ImGuiWindowFlags_HorizontalScrollbar, 2.00f)) {
                            scaleClampedHi = ImGui::GetCurrentWindow()->FontWindowScale;
                        }
                        ImGui::EndZoomedViewport();

                        zvSt.zoom = 0.50f;
                        if (ImGui::BeginZoomedViewport("##zv_lo", zvSt, ImVec2(0.0f, 40.0f), ImGuiWindowFlags_HorizontalScrollbar, 0.50f)) {
                            scaleClampedLo = ImGui::GetCurrentWindow()->FontWindowScale;
                        }
                        ImGui::EndZoomedViewport();

                        outerAfter = ImGui::GetCurrentWindow()->FontWindowScale;
                        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
                        zvSnap.VerifyBalanced("V160ZoomVpParentScaleWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();

                        IMGEE_TEST_CHECK(std::fabs(scaleDefault   - 1.25f)  < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(scaleComposed  - 1.875f) < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(scaleClampedHi - 3.50f)  < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(scaleClampedLo - 0.35f)  < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(outerAfter     - 1.40f)  < 0.002f);
                    }

                    // Helper to find the ##dv_markdown_body child window belonging to a given root window name prefix
                    auto findBodyWindowFor = [](const char* winPrefix) -> ImGuiWindow* {
                        ImGuiContext* g = ImGui::GetCurrentContext();
                        if (!g) return nullptr;
                        const size_t pLen = std::strlen(winPrefix);
                        for (int i = 0; i < g->Windows.Size; ++i) {
                            ImGuiWindow* w = g->Windows[i];
                            if (w && w->Name &&
                                std::strncmp(w->Name, winPrefix, pLen) == 0 &&
                                std::strstr(w->Name, "##dv_markdown_body") != nullptr)
                            {
                                return w;
                            }
                        }
                        return nullptr;
                    };

                    const std::string pzDoc =
                        "# Parent Zoom Heading\n\n"
                        "Sample paragraph for verifying **parentZoom** composition across chrome and body.\n\n"
                        "## Second Section\n\n"
                        "Additional body text with `inline code`.\n";

                    // 2. Standalone top-level DocumentViewer (parentZoom == 0.0f, size == (0,0)):
                    //    must remain at exact 1.0x chrome and state.viewport.zoom body (zero regression for ImgDocWindow),
                    //    even if the outer top-level window had a non-1.0 FontWindowScale set beforehand!
                    {
                        ImGui::DocumentViewerState dvStand;
                        dvStand.viewport.SetZoom(1.25f);
                        ImGui::DocumentViewerConfig dvStandCfg;
                        dvStandCfg.title = "Standalone Manual";
                        dvStandCfg.parentZoom = 0.0f;

                        static float s_CapturedBodyScale = 0.0f;
                        s_CapturedBodyScale = 0.0f;
                        ImGui::MarkdownConfig mdCap;
                        mdCap.formatCallback = [](const ImGui::MarkdownFormatInfo& info, bool start) {
                            ImGui::defaultMarkdownFormatCallback(info, start);
                            if (start && info.type == ImGui::MarkdownFormatType::HEADING && info.level == 1) {
                                s_CapturedBodyScale = ImGui::GetCurrentWindow()->FontWindowScale;
                            }
                        };
                        dvStandCfg.markdownConfig = &mdCap;

                        float restoredTopScale = 0.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(680.0f, 360.0f), ImGuiCond_Always);
                        ImGui::Begin("V160DvStandaloneWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot dvStandSnap = StackSnapshot::Capture();
                        ImGui::ImGeeCompat::SetWindowFontScale(1.50f); // Should NOT leak into standalone top-level viewer
                        (void)ImGui::DocumentViewer("##dv_stand", pzDoc, dvStand, &dvStandCfg, ImVec2(0.0f, 0.0f));
                        restoredTopScale = ImGui::GetCurrentWindow()->FontWindowScale;
                        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
                        dvStandSnap.VerifyBalanced("V160DvStandaloneWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();

                        IMGEE_TEST_CHECK(std::fabs(s_CapturedBodyScale - 1.25f) < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(dvStand.viewport.zoom - 1.25f) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(restoredTopScale - 1.50f) < 0.002f);
                    }

                    // 3. Embedded DocumentViewer with explicit parentZoom (0.70f, 1.00f, 1.75f) + open Find bar:
                    //    verifies chrome height scales monotonically with parentZoom, body scales by parentZoom * viewport.zoom,
                    //    and viewport.zoom remains relative (1.0f / 1.25f).
                    {
                        auto measureEmbedded = [&](const char* winName, float explicitParentZoom, float innerZoom,
                                                   bool openSearch, float& outChromeH, float& outBodyScale, float& outRelZoom) {
                            ImGui::DocumentViewerState dvEmb;
                            dvEmb.viewport.SetZoom(innerZoom);
                            if (openSearch) {
                                ImGui::OpenDocumentSearch(dvEmb);
                                std::snprintf(dvEmb.search_query, sizeof(dvEmb.search_query), "%s", "Zoom");
                            }
                            ImGui::DocumentViewerConfig dvEmbCfg;
                            dvEmbCfg.title      = "Embedded Manual";
                            dvEmbCfg.parentZoom = explicitParentZoom;
                            dvEmbCfg.showFooterCloseButton = true;

                            float frameTopY = 0.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(900.0f, 520.0f), ImGuiCond_Always);
                            ImGui::Begin(winName, nullptr, ImGuiWindowFlags_NoSavedSettings);
                            StackSnapshot embSnap = StackSnapshot::Capture();
                            frameTopY = ImGui::GetCursorScreenPos().y;
                            (void)ImGui::DocumentViewer("##dv_emb", pzDoc, dvEmb, &dvEmbCfg, ImVec2(0.0f, 440.0f));
                            embSnap.VerifyBalanced(winName);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();

                            ImGuiWindow* bodyWin = findBodyWindowFor(winName);
                            IMGEE_TEST_CHECK(bodyWin != nullptr);
                            outChromeH   = bodyWin ? (bodyWin->Pos.y - frameTopY) : 0.0f;
                            outBodyScale = bodyWin ? bodyWin->FontWindowScale : 0.0f;
                            outRelZoom   = dvEmb.viewport.zoom;
                        };

                        float ch070 = 0.0f, bs070 = 0.0f, rz070 = 0.0f;
                        float ch100 = 0.0f, bs100 = 0.0f, rz100 = 0.0f;
                        float ch175 = 0.0f, bs175 = 0.0f, rz175 = 0.0f;
                        float chComp = 0.0f, bsComp = 0.0f, rzComp = 0.0f;

                        measureEmbedded("V160DvEmb070",  0.70f, 1.00f, true,  ch070,  bs070,  rz070);
                        measureEmbedded("V160DvEmb100",  1.00f, 1.00f, true,  ch100,  bs100,  rz100);
                        measureEmbedded("V160DvEmb175",  1.75f, 1.00f, true,  ch175,  bs175,  rz175);
                        measureEmbedded("V160DvEmbComp", 1.75f, 1.25f, false, chComp, bsComp, rzComp);

                        IMGEE_TEST_CHECK(ch070 > 20.0f && ch070 < ch100);
                        IMGEE_TEST_CHECK(ch175 > ch100);
                        IMGEE_TEST_CHECK(std::fabs(bs070  - 0.70f)   < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(bs100  - 1.00f)   < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(bs175  - 1.75f)   < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(bsComp - 2.1875f) < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(rz070  - 1.00f)   < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(rz175  - 1.00f)   < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(rzComp - 1.25f)   < 0.001f);
                    }

                    // 4. Embedded DocumentViewer auto-detecting ambient outer BeginChild FontWindowScale (1.50f) when parentZoom == 0.0f:
                    {
                        ImGui::DocumentViewerState dvAuto;
                        dvAuto.viewport.SetZoom(1.25f);
                        ImGui::DocumentViewerConfig dvAutoCfg;
                        dvAutoCfg.title      = "Auto Parent Zoom";
                        dvAutoCfg.parentZoom = 0.0f;

                        float outerChildScaleAfter = 0.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(820.0f, 440.0f), ImGuiCond_Always);
                        ImGui::Begin("V160DvAutoWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot autoSnap = StackSnapshot::Capture();
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
                        ImGui::BeginChild("##outer_zoom_host", ImVec2(0.0f, 380.0f), ImGuiChildFlags_None);
#else
                        ImGui::BeginChild("##outer_zoom_host", ImVec2(0.0f, 380.0f), false);
#endif
                        ImGui::ImGeeCompat::SetWindowFontScale(1.50f);
                        (void)ImGui::DocumentViewer("##dv_auto", pzDoc, dvAuto, &dvAutoCfg, ImVec2(0.0f, 340.0f));
                        outerChildScaleAfter = ImGui::GetCurrentWindow()->FontWindowScale;
                        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
                        ImGui::EndChild();
                        autoSnap.VerifyBalanced("V160DvAutoWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();

                        ImGuiWindow* autoBody = findBodyWindowFor("V160DvAutoWin");
                        IMGEE_TEST_CHECK(autoBody != nullptr);
                        IMGEE_TEST_CHECK(autoBody && std::fabs(autoBody->FontWindowScale - 1.875f) < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(dvAuto.viewport.zoom - 1.25f) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(outerChildScaleAfter - 1.50f) < 0.002f);
                    }

                    // 5. Showcase Tab 7 (DocViewer) propagates master st.content_zoom across 75%, 100%, and 175%:
                    {
                        auto runShowcaseTab7At = [&](float targetZoom, float winW, float winH, float& outBodyScale) {
                            ImGui::SetImGeeDemoTab(6);
                            ImGui::SetImGeeDemoZoom(targetZoom);
                            ImGui::ImGeeDemoHostHooks demoHooks;
                            for (int f = 0; f < 2; ++f) {
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_Always);
                                ImGui::Begin("V160ShowcaseTab7ZoomWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                StackSnapshot tab7Snap = StackSnapshot::Capture();
                                ImGui::ShowImGeeDemoContent("##v160_tab7_zoom_demo", demoHooks);
                                tab7Snap.VerifyBalanced("V160ShowcaseTab7ZoomWin");
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }
                            ImGuiWindow* bodyWin = findBodyWindowFor("V160ShowcaseTab7ZoomWin");
                            IMGEE_TEST_CHECK(bodyWin != nullptr);
                            outBodyScale = bodyWin ? bodyWin->FontWindowScale : 0.0f;
                        };

                        float t7Low = 0.0f, t7Mid = 0.0f, t7High = 0.0f;
                        runShowcaseTab7At(0.75f,  720.0f, 520.0f, t7Low);
                        runShowcaseTab7At(1.00f,  920.0f, 620.0f, t7Mid);
                        runShowcaseTab7At(1.75f, 1280.0f, 780.0f, t7High);

                        IMGEE_TEST_CHECK(std::fabs(t7Low  - 0.75f) < 0.01f);
                        IMGEE_TEST_CHECK(std::fabs(t7Mid  - 1.00f) < 0.01f);
                        IMGEE_TEST_CHECK(std::fabs(t7High - 1.75f) < 0.01f);

                        // Restore default demo zoom & tab cleanly:
                        ImGui::SetImGeeDemoZoom(1.0f);
                        ImGui::SetImGeeDemoTab(0);
                    }
                }

                // 7zn. Universal Per-Context Wheel-Gesture Ownership Lock (2D & VR Anti-Hijack):
                {
#if !defined(IMGEE_WHEEL_GESTURE_LOCK_DEFINED)
#error "IMGEE_WHEEL_GESTURE_LOCK_DEFINED must be defined by wheel widget headers"
#endif
                    IMGEE_TEST_CHECK(std::fabs(ImGui::GetWheelGestureLockCooldown() - 0.45f) < 0.001f);
                    ImGui::ClearWheelGestureLock();

                    auto setWglInput = [&](ImGuiIO& targetIo, float mx, float my, float wheelY, bool lmbDown = false, bool rmbDown = false) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        targetIo.AddMousePosEvent(mx, my);
                        targetIo.AddMouseButtonEvent(0, lmbDown);
                        targetIo.AddMouseButtonEvent(1, rmbDown);
                        if (wheelY != 0.0f) targetIo.AddMouseWheelEvent(0.0f, wheelY);
#else
                        targetIo.MousePos     = ImVec2(mx, my);
                        targetIo.MouseDown[0] = lmbDown;
                        targetIo.MouseDown[1] = rmbDown;
                        targetIo.MouseWheel   = wheelY;
#endif
                    };

                    static const char* const kWglThemes[4] = { "Charcoal", "Rusty", "Dark", "Light" };
                    float wglZoom  = 1.00f;
                    int   wglTheme = 0;
                    bool  wglGlass = false;
                    float wglKnob  = 0.50f;
                    ImVec2 sliderPt(0.0f, 0.0f), comboPt(0.0f, 0.0f), togglePt(0.0f, 0.0f), knobPt(0.0f, 0.0f);
                    float wheelResidual = 0.0f;

                    auto runWglFrame = [&](float dt, bool capturePts) {
                        io.DeltaTime = dt;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(360.0f, 260.0f), ImGuiCond_Always);
                        ImGui::Begin("V160WheelGestureLockWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                        StackSnapshot wglSnap = StackSnapshot::Capture();

                        ImGui::SetNextItemWidth(160.0f);
                        (void)ImGui::MouseWheelSlider("Zoom##wgl_a", &wglZoom, 0.50f, 2.00f, "%.2f", 0, 0.05f);
                        if (capturePts) {
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            sliderPt = ImVec2(mn.x + 60.0f, (mn.y + mx.y) * 0.5f);
                        }

                        ImGui::SetNextItemWidth(160.0f);
                        (void)ImGui::MouseWheelCombo("Theme##wgl_b", &wglTheme, kWglThemes, 4, -1, true);
                        if (capturePts) {
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            comboPt = ImVec2(mn.x + 50.0f, (mn.y + mx.y) * 0.5f);
                        }

                        (void)ImGui::ToggleButton("Glass##wgl_c", &wglGlass);
                        if (capturePts) {
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            togglePt = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                        }

                        (void)ImGui::DimmerKnob("##wgl_d", &wglKnob, 0.05f, 1.00f, 0.80f, "%.0f%%", 16.0f, 0.05f, true, 0.0f, ImGuiKnobFlags_NoValueText);
                        if (capturePts) {
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            knobPt = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                        }

                        wheelResidual = io.MouseWheel;
                        wglSnap.VerifyBalanced("V160WheelGestureLockWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    };

                    setWglInput(io, 4.0f, 4.0f, 0.0f);
                    runWglFrame(1.0f / 60.0f, true);
                    setWglInput(io, sliderPt.x, sliderPt.y, 0.0f);
                    runWglFrame(1.0f / 60.0f, false);

                    // 1. Start wheel gesture on Widget A (MouseWheelSlider), then drift onto Widget B
                    //    (MouseWheelCombo) and hold a continuous 1.80s stream (12 ticks @ 0.15s each):
                    //    Widget B MUST stay sealed across the entire unbroken stream & wheel must be consumed!
                    setWglInput(io, sliderPt.x, sliderPt.y, 1.0f);
                    runWglFrame(1.0f / 60.0f, false);
                    IMGEE_TEST_CHECK(std::fabs(wglZoom - 1.05f) < 0.001f);

                    for (int tick = 0; tick < 12; ++tick) {
                        setWglInput(io, comboPt.x, comboPt.y, -1.0f);
                        runWglFrame(0.15f, false);
                        IMGEE_TEST_CHECK(wglTheme == 0);
                        IMGEE_TEST_CHECK(std::fabs(wheelResidual) < 0.0001f);
                    }

                    // Drifting onto ToggleButton and DimmerKnob within < 0.45s also stays sealed
                    // (move pointer first so ImGui's ConfigInputTrickleEventQueue delivers wheel on the exact frame):
                    setWglInput(io, togglePt.x, togglePt.y, 0.0f);
                    runWglFrame(1.0f / 60.0f, false);
                    setWglInput(io, togglePt.x, togglePt.y, 1.0f);
                    runWglFrame(0.15f, false);
                    IMGEE_TEST_CHECK(!wglGlass);
                    IMGEE_TEST_CHECK(std::fabs(wheelResidual) < 0.0001f);

                    setWglInput(io, knobPt.x, knobPt.y, 0.0f);
                    runWglFrame(1.0f / 60.0f, false);
                    setWglInput(io, knobPt.x, knobPt.y, 1.0f);
                    runWglFrame(0.15f, false);
                    IMGEE_TEST_CHECK(std::fabs(wglKnob - 0.50f) < 0.001f);
                    IMGEE_TEST_CHECK(std::fabs(wheelResidual) < 0.0001f);

                    // 2. Pausing wheel input for >= 0.45s (4 idle frames @ 0.15s = 0.60s) releases the lock:
                    for (int idle = 0; idle < 4; ++idle) {
                        setWglInput(io, comboPt.x, comboPt.y, 0.0f);
                        runWglFrame(0.15f, false);
                    }
                    setWglInput(io, comboPt.x, comboPt.y, -1.0f);
                    runWglFrame(1.0f / 60.0f, false);
                    IMGEE_TEST_CHECK(wglTheme == 1);

                    // 3. Clicking ANY mouse button (even on empty background!) immediately clears the lock
                    //    so scrolling ToggleButton on the very next frame (< 0.05s) works with 0s wait:
                    setWglInput(io, 4.0f, 4.0f, 0.0f, false, false);
                    runWglFrame(1.0f / 60.0f, false);
                    setWglInput(io, 4.0f, 4.0f, 0.0f, true, false);
                    runWglFrame(1.0f / 60.0f, false);
                    setWglInput(io, togglePt.x, togglePt.y, 0.0f, false, false);
                    runWglFrame(1.0f / 60.0f, false);
                    setWglInput(io, togglePt.x, togglePt.y, 1.0f, false, false);
                    runWglFrame(1.0f / 60.0f, false);
                    IMGEE_TEST_CHECK(wglGlass);

                    // Right-click also immediately clears ToggleButton's lock so DimmerKnob turns right away:
                    setWglInput(io, 4.0f, 4.0f, 0.0f, false, false);
                    runWglFrame(1.0f / 60.0f, false);
                    setWglInput(io, 4.0f, 4.0f, 0.0f, false, true);
                    runWglFrame(1.0f / 60.0f, false);
                    setWglInput(io, knobPt.x, knobPt.y, 0.0f, false, false);
                    runWglFrame(1.0f / 60.0f, false);
                    setWglInput(io, knobPt.x, knobPt.y, 1.0f, false, false);
                    runWglFrame(1.0f / 60.0f, false);
                    IMGEE_TEST_CHECK(std::fabs(wglKnob - 0.55f) < 0.001f);

                    // 4. Scroll-defeat (IsCurrentWindowScrollableY()) still lets scrollable parent windows scroll
                    //    without eating wheel or mutating widgets:
                    {
                        ImGui::ClearWheelGestureLock();
                        float sdSlider = 0.50f;
                        ImVec2 sdSliderPt(0.0f, 0.0f);
                        float sdScrollY = 0.0f;

                        auto runScrollDefeatFrame = [&](bool capturePt) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(240.0f, 90.0f), ImGuiCond_Always);
                            ImGui::Begin("V160WheelScrollDefeatWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            ImGui::SetNextItemWidth(140.0f);
                            (void)ImGui::MouseWheelSlider("##wgl_sd_slider", &sdSlider, 0.0f, 1.0f, "%.2f", 0, 0.10f);
                            if (capturePt) {
                                const ImVec2 mn = ImGui::GetItemRectMin();
                                const ImVec2 mx = ImGui::GetItemRectMax();
                                sdSliderPt = ImVec2(mn.x + 60.0f, (mn.y + mx.y) * 0.5f);
                            }
                            ImGui::Dummy(ImVec2(10.0f, 260.0f)); // Guarantee ScrollMax.y > 0
                            sdScrollY = ImGui::GetScrollY();
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        setWglInput(io, 4.0f, 4.0f, 0.0f);
                        runScrollDefeatFrame(true);
                        runScrollDefeatFrame(false); // Settle ScrollMax.y > 0

                        setWglInput(io, sdSliderPt.x, sdSliderPt.y, -2.0f);
                        runScrollDefeatFrame(false);
                        setWglInput(io, sdSliderPt.x, sdSliderPt.y, 0.0f);
                        runScrollDefeatFrame(false);
                        IMGEE_TEST_CHECK(std::fabs(sdSlider - 0.50f) < 0.001f);
                        IMGEE_TEST_CHECK(sdScrollY > 1.0f);
                    }

                    // 5. Multi-context isolation: two separate ImGuiContext* instances hold independent locks:
                    {
                        ImGui::ClearWheelGestureLock();
                        // Claim lock on Widget A (Zoom slider) in primary ctx:
                        setWglInput(io, sliderPt.x, sliderPt.y, 0.0f);
                        runWglFrame(1.0f / 60.0f, false);
                        setWglInput(io, sliderPt.x, sliderPt.y, 1.0f);
                        runWglFrame(1.0f / 60.0f, false);
                        IMGEE_TEST_CHECK(std::fabs(wglZoom - 1.10f) < 0.001f);

                        // Create isolated second ImGuiContext sharing font atlas:
                        ImGuiContext* ctx2 = ImGui::CreateContext(io.Fonts);
                        ImGui::SetCurrentContext(ctx2);
                        ImGuiIO& io2 = ImGui::GetIO();
                        io2.DisplaySize = ImVec2(640.0f, 480.0f);
                        io2.DeltaTime   = 1.0f / 60.0f;
                        io2.IniFilename = nullptr;
                        bool ctx2Toggle = false;
                        ImVec2 ctx2TogglePt(0.0f, 0.0f);

                        auto runCtx2Frame = [&](bool capturePt) {
                            io2.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(260.0f, 120.0f), ImGuiCond_Always);
                            ImGui::Begin("V160WheelCtx2Win", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            (void)ImGui::ToggleButton("Ctx2Toggle##wgl_ctx2", &ctx2Toggle);
                            if (capturePt) {
                                const ImVec2 mn = ImGui::GetItemRectMin();
                                const ImVec2 mx = ImGui::GetItemRectMax();
                                ctx2TogglePt = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                            }
                            ImGui::End();
                            ImGui::Render();
                        };

                        setWglInput(io2, 4.0f, 4.0f, 0.0f);
                        runCtx2Frame(true);
                        setWglInput(io2, ctx2TogglePt.x, ctx2TogglePt.y, 0.0f);
                        runCtx2Frame(false);
                        // Immediately scroll ToggleButton in ctx2 -> MUST work on tick 1 despite primary ctx lock!
                        setWglInput(io2, ctx2TogglePt.x, ctx2TogglePt.y, 1.0f);
                        runCtx2Frame(false);
                        IMGEE_TEST_CHECK(ctx2Toggle);

                        ImGui::ClearWheelGestureLock();
                        ImGui::DestroyContext(ctx2);
                        ImGui::SetCurrentContext(ctx);

                        // Back in primary ctx (< 0.45s since Widget A scrolled): Widget B is STILL locked out!
                        const int themeBefore = wglTheme;
                        setWglInput(io, comboPt.x, comboPt.y, 0.0f);
                        runWglFrame(1.0f / 60.0f, false);
                        setWglInput(io, comboPt.x, comboPt.y, -1.0f);
                        runWglFrame(1.0f / 60.0f, false);
                        IMGEE_TEST_CHECK(wglTheme == themeBefore);
                        IMGEE_TEST_CHECK(std::fabs(wheelResidual) < 0.0001f);
                    }

                    // Clean up lock & input state cleanly:
                    ImGui::SetWheelGestureLockCooldown(0.45f);
                    ImGui::ClearWheelGestureLock();
                    setWglInput(io, 4.0f, 4.0f, 0.0f, false, false);
                    runWglFrame(1.0f / 60.0f, false);
                }

                // 7zo. Click-to-Toggle (*Link) Tooltips Stay Pinned Across Unhover & (-FLT_MAX) Cursor Clear:
                {
                    auto setPinInput = [&](float mx, float my, bool lmbDown = false, float wheelY = 0.0f) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        io.AddMousePosEvent(mx, my);
                        io.AddMouseButtonEvent(0, lmbDown);
                        if (wheelY != 0.0f) io.AddMouseWheelEvent(0.0f, wheelY);
#else
                        io.MousePos     = ImVec2(mx, my);
                        io.MouseDown[0] = lmbDown;
                        io.MouseWheel   = wheelY;
#endif
                    };

                    ImGui::TimedTooltip::TooltipConfig pinCfg = ImGui::TimedTooltip::GetConfig();
                    pinCfg.hover_delay_cycles   = 6;
                    pinCfg.grace_period_cycles  = 3;
                    pinCfg.max_display_cycles   = 600;
                    pinCfg.size_skew_multiplier = 0.0f;
                    pinCfg.enable_wiggle_latch  = true;
                    ImGui::TimedTooltip::ClearActiveTooltip();

                    ImVec2 ptA(0.0f, 0.0f), ptB(0.0f, 0.0f), ptC(0.0f, 0.0f);
                    ImGuiID idA = 0, idB = 0, idC = 0, activeTip = 0;
                    bool shownA = false, shownB = false, shownC = false;

                    auto runPinFrame = [&](bool captureGeom, const ImGui::TimedTooltip::TooltipConfig* cfgOverride = nullptr) {
                        const ImGui::TimedTooltip::TooltipConfig* c = cfgOverride ? cfgOverride : &pinCfg;
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(360.0f, 220.0f), ImGuiCond_Always);
                        ImGui::Begin("V160ClickPinnedTooltipWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        StackSnapshot pinSnap = StackSnapshot::Capture();

                        (void)ImGui::Button("Link A##pin_a", ImVec2(140.0f, 26.0f));
                        if (captureGeom) {
                            idA = ImGui::GetItemID();
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            ptA = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                        }
                        shownA = ImGui::TimedTooltip::TextLink(c, "Pinned plain tooltip A");

                        (void)ImGui::Button("Link B##pin_b", ImVec2(140.0f, 26.0f));
                        if (captureGeom) {
                            idB = ImGui::GetItemID();
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            ptB = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                        }
                        shownB = ImGui::TimedTooltip::TextMDLink(c, "**Pinned Markdown** tooltip B");

                        (void)ImGui::Button("Hover C##pin_c", ImVec2(140.0f, 26.0f));
                        if (captureGeom) {
                            idC = ImGui::GetItemID();
                            const ImVec2 mn = ImGui::GetItemRectMin();
                            const ImVec2 mx = ImGui::GetItemRectMax();
                            ptC = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                        }
                        shownC = ImGui::TimedTooltip::Text(c, "Normal hover tooltip C");

                        activeTip = ImGui::TimedTooltip::GetActiveTooltipID();
                        pinSnap.VerifyBalanced("V160ClickPinnedTooltipWin");
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                    };

                    auto clickAt = [&](const ImVec2& pt, const ImGui::TimedTooltip::TooltipConfig* cfgOverride = nullptr) {
                        setPinInput(pt.x, pt.y, false);
                        runPinFrame(false, cfgOverride);
                        setPinInput(pt.x, pt.y, true);
                        runPinFrame(false, cfgOverride);
                        setPinInput(pt.x, pt.y, false);
                        runPinFrame(false, cfgOverride);
                    };

                    setPinInput(4.0f, 4.0f, false);
                    runPinFrame(true);

                    // 1. Clicking Link A opens it pinned & survives (-FLT_MAX, -FLT_MAX) cursor invalidation for 25 frames:
                    clickAt(ptA);
                    IMGEE_TEST_CHECK(shownA);
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[idA].pinned_by_click);
                    IMGEE_TEST_CHECK(activeTip == idA);

                    for (int f = 0; f < 25; ++f) {
                        setPinInput(-FLT_MAX, -FLT_MAX, false);
                        runPinFrame(false);
                        IMGEE_TEST_CHECK(shownA);
                        IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[idA].pinned_by_click);
                    }

                    // 2. Clicking Link A again toggles it OFF cleanly:
                    clickAt(ptA);
                    IMGEE_TEST_CHECK(!shownA);
                    IMGEE_TEST_CHECK(!ImGui::TimedTooltip::GetTooltipStateMap()[idA].pinned_by_click);
                    IMGEE_TEST_CHECK(activeTip == 0);

                    // 3. Clicking elsewhere (!is_hovered, cur_frame > opened_frame) dismisses pinned Link A immediately:
                    clickAt(ptA);
                    IMGEE_TEST_CHECK(shownA);
                    setPinInput(4.0f, 4.0f, false);
                    runPinFrame(false);
                    IMGEE_TEST_CHECK(shownA); // Still within grace_period_cycles on frame 1; outside click dismisses immediately
                    setPinInput(4.0f, 4.0f, true);
                    runPinFrame(false);
                    IMGEE_TEST_CHECK(!shownA);
                    IMGEE_TEST_CHECK(!ImGui::TimedTooltip::GetTooltipStateMap()[idA].pinned_by_click);
                    setPinInput(4.0f, 4.0f, false);
                    runPinFrame(false);

                    // 4. Clicking Link B while Link A is pinned immediately closes Link A & opens Link B pinned
                    //    (and Link B survives 20 frames of -FLT_MAX); then clicking Link A reverses cleanly:
                    clickAt(ptA);
                    IMGEE_TEST_CHECK(shownA);
                    setPinInput(-FLT_MAX, -FLT_MAX, false);
                    runPinFrame(false);
                    IMGEE_TEST_CHECK(shownA);

                    // Click Link B:
                    setPinInput(ptB.x, ptB.y, false);
                    runPinFrame(false);
                    setPinInput(ptB.x, ptB.y, true);
                    runPinFrame(false);
                    IMGEE_TEST_CHECK(!shownA);
                    IMGEE_TEST_CHECK(shownB);
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[idB].pinned_by_click);
                    setPinInput(ptB.x, ptB.y, false);
                    runPinFrame(false);
                    for (int f = 0; f < 20; ++f) {
                        setPinInput(-FLT_MAX, -FLT_MAX, false);
                        runPinFrame(false);
                        IMGEE_TEST_CHECK(!shownA);
                        IMGEE_TEST_CHECK(shownB);
                    }

                    // Reverse order: click Link A while Link B is pinned:
                    clickAt(ptA);
                    IMGEE_TEST_CHECK(shownA);
                    IMGEE_TEST_CHECK(!shownB);
                    IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[idA].pinned_by_click);
                    IMGEE_TEST_CHECK(!ImGui::TimedTooltip::GetTooltipStateMap()[idB].pinned_by_click);

                    // 5. Hovering another tooltip target (Hover C) preempts pinned Link A:
                    setPinInput(ptC.x, ptC.y, false);
                    runPinFrame(false); // Hover C runs after Link A and preempts active_id
                    runPinFrame(false); // Next frame Link A is closed
                    IMGEE_TEST_CHECK(!shownA);
                    IMGEE_TEST_CHECK(!ImGui::TimedTooltip::GetTooltipStateMap()[idA].pinned_by_click);

                    // 6. Active input (wheel scroll & host window move) dismisses pinned Link A immediately:
                    clickAt(ptA);
                    IMGEE_TEST_CHECK(shownA);
                    setPinInput(4.0f, 4.0f, false, 0.0f);
                    runPinFrame(false);
                    setPinInput(4.0f, 4.0f, false, 1.0f);
                    runPinFrame(false);
                    IMGEE_TEST_CHECK(!shownA);

                    clickAt(ptA);
                    IMGEE_TEST_CHECK(shownA);
                    ImGui::TimedTooltip::SetHostWindowMovingCallback([]() -> bool { return true; });
                    setPinInput(-FLT_MAX, -FLT_MAX, false);
                    runPinFrame(false);
                    IMGEE_TEST_CHECK(!shownA);
                    IMGEE_TEST_CHECK(!ImGui::TimedTooltip::GetTooltipStateMap()[idA].pinned_by_click);
                    ImGui::TimedTooltip::SetHostWindowMovingCallback(nullptr);

                    // 7. With pin_click_toggled_tooltips = false, max_display_cycles auto-expires a pinned tooltip
                    //    even when mouse wiggles in 2D (default pin_click_toggled_tooltips = true is verified in 7zz):
                    {
                        ImGui::TimedTooltip::TooltipConfig shortCfg = pinCfg;
                        shortCfg.max_display_cycles         = 15;
                        shortCfg.size_skew_multiplier       = 0.0f;
                        shortCfg.enable_wiggle_latch        = true;
                        shortCfg.pin_click_toggled_tooltips = false;
                        clickAt(ptA, &shortCfg);
                        IMGEE_TEST_CHECK(shownA);
                        for (int f = 0; f < 25; ++f) {
                            const float wx = (f % 2 == 0) ? 4.0f : 12.0f;
                            setPinInput(wx, 4.0f, false);
                            runPinFrame(false, &shortCfg);
                        }
                        IMGEE_TEST_CHECK(!shownA);
                        IMGEE_TEST_CHECK(!ImGui::TimedTooltip::GetTooltipStateMap()[idA].pinned_by_click);
                    }

                    // 8. Normal hover tooltip (Hover C, non-click) still dismisses immediately on (-FLT_MAX)
                    //    and after grace_period_cycles on normal unhover (zero behavior change):
                    setPinInput(ptC.x, ptC.y, false);
                    for (int f = 0; f < 6; ++f) runPinFrame(false);
                    IMGEE_TEST_CHECK(shownC);
                    IMGEE_TEST_CHECK(!ImGui::TimedTooltip::GetTooltipStateMap()[idC].pinned_by_click);

                    setPinInput(-FLT_MAX, -FLT_MAX, false);
                    runPinFrame(false);
                    IMGEE_TEST_CHECK(!shownC);

                    setPinInput(ptC.x, ptC.y, false);
                    for (int f = 0; f < 6; ++f) runPinFrame(false);
                    IMGEE_TEST_CHECK(shownC);
                    setPinInput(4.0f, 4.0f, false);
                    for (int f = 0; f < pinCfg.grace_period_cycles + 2; ++f) runPinFrame(false);
                    IMGEE_TEST_CHECK(!shownC);

                    // 9. Click-toggle arriving on an unhovered frame with (-FLT_MAX) still opens pinned
                    //    and anchors cleanly from ItemRectMax (never -FLT_MAX):
                    {
                        ImGui::TimedTooltip::ClearActiveTooltip();
                        setPinInput(-FLT_MAX, -FLT_MAX, false);
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(320.0f, 140.0f), ImGuiCond_Always);
                        ImGui::Begin("V160UnhoveredClickPinWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                        (void)ImGui::Button("VR Click Target##pin_vr", ImVec2(120.0f, 26.0f));
                        const ImGuiID vrId = ImGui::GetItemID();
                        ImGui::TimedTooltip::HandleTooltipClick(vrId, true, true);
                        const bool vrOpened = ImGui::TimedTooltip::BeginStationaryTooltipProxy(vrId, false, &pinCfg);
                        if (vrOpened) {
                            ImGui::TextUnformatted("VR anchored tip");
                            ImGui::TimedTooltip::EndStationaryTooltip(vrId);
                        }
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();

                        IMGEE_TEST_CHECK(vrOpened);
                        const auto& vrSt = ImGui::TimedTooltip::GetTooltipStateMap()[vrId];
                        IMGEE_TEST_CHECK(vrSt.pinned_by_click);
                        IMGEE_TEST_CHECK(vrSt.locked_pos.x > 0.0f && vrSt.locked_pos.y > 0.0f);
                    }

                    // Clean up cleanly:
                    ImGui::TimedTooltip::ClearActiveTooltip();
                    setPinInput(4.0f, 4.0f, false, 0.0f);
                    runPinFrame(false);
                }

                // 7zp. Left-Aligned Zoom & 0.50s Debounced Resize Commits (Showcase & DocumentViewer):
                {
                    auto setDebInput = [&](float mx, float my, bool lmbDown = false, float wheelY = 0.0f) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                        io.AddMousePosEvent(mx, my);
                        io.AddMouseButtonEvent(0, lmbDown);
                        if (wheelY != 0.0f) io.AddMouseWheelEvent(0.0f, wheelY);
#else
                        io.MousePos     = ImVec2(mx, my);
                        io.MouseDown[0] = lmbDown;
                        io.MouseWheel   = wheelY;
#endif
                    };

                    // 1. Showcase wheel burst debouncing (0.50s default): live zoom updates immediately,
                    //    on_zoom_changed waits >= 0.50s then fires ONCE with (1.00f -> 1.15f):
                    {
                        struct DemoDebLog {
                            int calls = 0;
                            float oldZ = 0.0f;
                            float newZ = 0.0f;
                        } dLog;
                        ImGui::ImGeeDemoHostHooks dHooks;
                        IMGEE_TEST_CHECK(std::fabs(dHooks.zoom_commit_delay_sec - 0.50f) < 0.001f);
                        dHooks.user_data = &dLog;
                        dHooks.on_zoom_changed = [](float oz, float nz, int, int, void* ud) {
                            DemoDebLog* l = static_cast<DemoDebLog*>(ud);
                            ++l->calls;
                            l->oldZ = oz;
                            l->newZ = nz;
                        };

                        ImVec2 dSliderPt(0.0f, 0.0f);
                        auto runDemoDebFrame = [&](float dt, bool capturePt) {
                            io.DeltaTime = dt;
                            ImGui::SetImGeeDemoTab(0);
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(900.0f, 620.0f), ImGuiCond_Always);
                            ImGui::Begin("V160ShowcaseDebounceWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot ddSnap = StackSnapshot::Capture();
                            ImGui::ShowImGeeDemoContent("##v160_showcase_deb", dHooks);
                            if (capturePt) {
                                ImGeeDemoDetail::ImGeeDemoState& dst =
                                    ImGeeDemoDetail::GetOrCreateDemoState(ImGui::GetID("##v160_showcase_deb"));
                                dSliderPt = ImVec2(
                                    (dst.zoom_slider_rect_min.x + dst.zoom_slider_rect_max.x) * 0.5f,
                                    (dst.zoom_slider_rect_min.y + dst.zoom_slider_rect_max.y) * 0.5f);
                                IMGEE_TEST_CHECK(dst.zoom_suite_rect_max.x < dst.top_right_group_rect_min.x);
                            }
                            ddSnap.VerifyBalanced("V160ShowcaseDebounceWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        ImGui::ClearWheelGestureLock();
                        setDebInput(4.0f, 4.0f, false, 0.0f);
                        runDemoDebFrame(1.0f / 60.0f, true);
                        setDebInput(dSliderPt.x, dSliderPt.y, false, 0.0f);
                        runDemoDebFrame(1.0f / 60.0f, false);

                        // 3 wheel ticks spaced 0.15s apart (1.00 -> 1.05 -> 1.10 -> 1.15):
                        for (int k = 1; k <= 3; ++k) {
                            setDebInput(dSliderPt.x, dSliderPt.y, false, 1.0f);
                            runDemoDebFrame(0.15f, false);
                            IMGEE_TEST_CHECK(std::fabs(ImGui::GetImGeeDemoZoom() - (1.00f + 0.05f * static_cast<float>(k))) < 0.005f);
                            IMGEE_TEST_CHECK(dLog.calls == 0);
                        }
                        // At 0.30s after last tick (< 0.50s), still MUST NOT commit:
                        setDebInput(dSliderPt.x, dSliderPt.y, false, 0.0f);
                        runDemoDebFrame(0.15f, false);
                        runDemoDebFrame(0.15f, false);
                        IMGEE_TEST_CHECK(dLog.calls == 0);

                        // Advance past 0.50s (0.30 + 0.25 = 0.55s) -> fires ONCE with (1.00f, 1.15f):
                        runDemoDebFrame(0.25f, false);
                        IMGEE_TEST_CHECK(dLog.calls == 1);
                        IMGEE_TEST_CHECK(std::fabs(dLog.oldZ - 1.00f) < 0.005f);
                        IMGEE_TEST_CHECK(std::fabs(dLog.newZ - 1.15f) < 0.005f);

                        // Restore default demo zoom cleanly:
                        ImGui::SetImGeeDemoZoom(1.0f);
                        setDebInput(4.0f, 4.0f, false, 0.0f);
                        runDemoDebFrame(1.0f / 60.0f, false);
                    }

                    // 2. DocumentViewer Row 1 Left-Aligned Zoom (showTitle = false & true) + 0.50s Debounced onZoomChanged
                    //    vs immediate commit on slider-drag release:
                    {
                        const std::string debDoc =
                            "# Debounced Zoom Doc\n\n"
                            "Paragraph verifying left-aligned Row 1 zoom, optional title hiding, and 0.50s debounced commits.\n\n"
                            "## Details\n\nSecond paragraph.\n";

                        struct DvDebLog {
                            int calls = 0;
                            float oldZ = 0.0f;
                            float newZ = 0.0f;
                        } dvLog;

                        ImGui::DocumentViewerState dvSt;
                        ImGui::DocumentViewerConfig dvCfg;
                        IMGEE_TEST_CHECK(dvCfg.showTitle == true);
                        IMGEE_TEST_CHECK(std::fabs(dvCfg.zoomCommitDelaySec - 0.325f) < 0.001f);
                        dvCfg.title            = "Flight Manual";
                        dvCfg.showFitButton    = true;
                        dvCfg.externalPdfPath  = "manual.pdf";
                        dvCfg.showCursorToggle = true;
                        dvCfg.showPopOutButton = true;
                        dvCfg.showCloseButton  = true;
                        dvCfg.userData         = &dvLog;
                        dvCfg.onZoomChanged    = [](float oz, float nz, void* ud) {
                            DvDebLog* l = static_cast<DvDebLog*>(ud);
                            ++l->calls;
                            l->oldZ = oz;
                            l->newZ = nz;
                        };

                        auto runDvDebFrame = [&](float dt, float winW, bool showTitleFlag) {
                            dvCfg.showTitle = showTitleFlag;
                            io.DeltaTime = dt;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(winW, 380.0f), ImGuiCond_Always);
                            ImGui::Begin("V160DvLeftZoomDebounceWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot dvdSnap = StackSnapshot::Capture();
                            (void)ImGui::DocumentViewer("##v160_dv_deb", debDoc, dvSt, &dvCfg, ImVec2(0.0f, 0.0f));
                            dvdSnap.VerifyBalanced("V160DvLeftZoomDebounceWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        ImGui::ClearWheelGestureLock();
                        setDebInput(4.0f, 4.0f, false, 0.0f);

                        // 2a. Verify left-aligned Zoom & right-aligned action buttons with showTitle = false:
                        runDvDebFrame(1.0f / 60.0f, 760.0f, false);
                        IMGEE_TEST_CHECK(dvSt._zoom_suite_rect_min.x < 20.0f + 30.0f);
                        IMGEE_TEST_CHECK(dvSt._right_actions_rect_min.x > dvSt._zoom_suite_rect_max.x + 50.0f);
                        IMGEE_TEST_CHECK(dvSt._right_actions_rect_max.x > 20.0f + 700.0f);
                        IMGEE_TEST_CHECK(dvSt._right_actions_rect_max.x <= 20.0f + 760.0f + 1.0f);

                        // 2b. Verify left-aligned Zoom & right-aligned action buttons with showTitle = true (wide & narrow):
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        IMGEE_TEST_CHECK(dvSt._zoom_suite_rect_min.x < 20.0f + 30.0f);
                        IMGEE_TEST_CHECK(dvSt._right_actions_rect_min.x > dvSt._zoom_suite_rect_max.x + 50.0f);
                        runDvDebFrame(1.0f / 60.0f, 380.0f, true);
                        IMGEE_TEST_CHECK(dvSt._zoom_suite_rect_min.x < 20.0f + 30.0f);
                        IMGEE_TEST_CHECK(dvSt._right_actions_rect_min.x > dvSt._zoom_suite_rect_max.x);

                        // Re-settle at 760px and capture slider & [+] centers:
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        const ImVec2 dvSliderPt(
                            (dvSt._zoom_slider_rect_min.x + dvSt._zoom_slider_rect_max.x) * 0.5f,
                            (dvSt._zoom_slider_rect_min.y + dvSt._zoom_slider_rect_max.y) * 0.5f);
                        const ImVec2 dvIncPt(
                            (dvSt._zoom_inc_rect_min.x + dvSt._zoom_inc_rect_max.x) * 0.5f,
                            (dvSt._zoom_inc_rect_min.y + dvSt._zoom_inc_rect_max.y) * 0.5f);

                        // 2c. Wheel burst on ##dv_zoom_slider (3 ticks @ 0.15s: 1.00 -> 1.02 -> 1.04 -> 1.06):
                        setDebInput(dvSliderPt.x, dvSliderPt.y, false, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        for (int k = 1; k <= 3; ++k) {
                            setDebInput(dvSliderPt.x, dvSliderPt.y, false, 1.0f);
                            runDvDebFrame(0.15f, 760.0f, true);
                            IMGEE_TEST_CHECK(std::fabs(dvSt.viewport.zoom - (1.00f + 0.02f * static_cast<float>(k))) < 0.002f);
                            IMGEE_TEST_CHECK(dvLog.calls == 0);
                        }
                        // Also click [+] stepper once within debounce window (1.06 -> 1.11):
                        setDebInput(dvIncPt.x, dvIncPt.y, false, 0.0f);
                        runDvDebFrame(0.10f, 760.0f, true);
                        setDebInput(dvIncPt.x, dvIncPt.y, true, 0.0f);
                        runDvDebFrame(0.05f, 760.0f, true);
                        setDebInput(dvIncPt.x, dvIncPt.y, false, 0.0f);
                        runDvDebFrame(0.05f, 760.0f, true);
                        IMGEE_TEST_CHECK(std::fabs(dvSt.viewport.zoom - 1.11f) < 0.002f);
                        IMGEE_TEST_CHECK(dvLog.calls == 0);

                        // 0.20s idle (< 0.325s) -> still 0 callbacks:
                        runDvDebFrame(0.10f, 760.0f, true);
                        runDvDebFrame(0.10f, 760.0f, true);
                        IMGEE_TEST_CHECK(dvLog.calls == 0);

                        // Cross 0.325s -> fires ONCE with (1.00f, 1.11f):
                        runDvDebFrame(0.20f, 760.0f, true);
                        IMGEE_TEST_CHECK(dvLog.calls == 1);
                        IMGEE_TEST_CHECK(std::fabs(dvLog.oldZ - 1.00f) < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(dvLog.newZ - 1.11f) < 0.002f);

                        // 2d. Slider drag commits IMMEDIATELY on mouse release (zero debounce wait):
                        setDebInput(dvSliderPt.x, dvSliderPt.y, false, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        setDebInput(dvSliderPt.x, dvSliderPt.y, true, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        setDebInput(dvSt._zoom_slider_rect_max.x - 6.0f, dvSliderPt.y, true, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        IMGEE_TEST_CHECK(dvSt.viewport.zoom > 1.80f);
                        IMGEE_TEST_CHECK(dvLog.calls == 1); // Deferred while still dragging!

                        // Release drag -> commits IMMEDIATELY on this exact 1/60s frame:
                        setDebInput(dvSt._zoom_slider_rect_max.x - 6.0f, dvSliderPt.y, false, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        IMGEE_TEST_CHECK(dvLog.calls == 2);
                        IMGEE_TEST_CHECK(std::fabs(dvLog.oldZ - 1.11f) < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(dvLog.newZ - dvSt.viewport.zoom) < 0.002f);

                        // 2e. 1-click Reset / Restore Zoom commits IMMEDIATELY (0ms, no 0.325s wait):
                        const float preResetZ = dvSt.viewport.zoom;
                        const float incBtnW = dvSt._zoom_inc_rect_max.x - dvSt._zoom_inc_rect_min.x;
                        const ImVec2 dvRstPt(
                            dvSt._zoom_inc_rect_max.x + 2.0f + incBtnW * 0.5f,
                            (dvSt._zoom_inc_rect_min.y + dvSt._zoom_inc_rect_max.y) * 0.5f);
                        setDebInput(dvRstPt.x, dvRstPt.y, false, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        setDebInput(dvRstPt.x, dvRstPt.y, true, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        setDebInput(dvRstPt.x, dvRstPt.y, false, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        IMGEE_TEST_CHECK(std::fabs(dvSt.viewport.zoom - 1.00f) < 0.002f);
                        IMGEE_TEST_CHECK(dvLog.calls == 3);
                        IMGEE_TEST_CHECK(std::fabs(dvLog.oldZ - preResetZ) < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(dvLog.newZ - 1.00f) < 0.002f);

                        // Click again to Restore -> also commits IMMEDIATELY (0ms):
                        setDebInput(dvRstPt.x, dvRstPt.y, true, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        setDebInput(dvRstPt.x, dvRstPt.y, false, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                        IMGEE_TEST_CHECK(std::fabs(dvSt.viewport.zoom - preResetZ) < 0.002f);
                        IMGEE_TEST_CHECK(dvLog.calls == 4);
                        IMGEE_TEST_CHECK(std::fabs(dvLog.oldZ - 1.00f) < 0.002f);
                        IMGEE_TEST_CHECK(std::fabs(dvLog.newZ - preResetZ) < 0.002f);

                        // 2f. Markdown TimedTooltip suppresses showCodeCopyButton on fenced code blocks:
                        {
                            struct TipCopyProbe {
                                int  codeBlockCalls = 0;
                                bool observedCopyBtn = true;
                            } tipCopyProbe;

                            const ImGui::MarkdownConfig* prevDefMd = ImGui::GetDefaultMarkdownConfig();
                            ImGui::MarkdownConfig probeMd = prevDefMd ? *prevDefMd : ImGui::MarkdownConfig();
                            probeMd.showCodeCopyButton = true;
                            probeMd.userData = &tipCopyProbe;
                            probeMd.codeBlockCallback = [](const ImGui::MarkdownCodeBlockData& data) {
                                TipCopyProbe* p = static_cast<TipCopyProbe*>(data.userData);
                                ++p->codeBlockCalls;
                                const ImGui::MarkdownConfig* active = ImGui::GetActiveMarkdownConfig();
                                p->observedCopyBtn = active ? active->showCodeCopyButton : true;
                            };
                            ImGui::SetDefaultMarkdownConfig(&probeMd);

                            ImGui::TimedTooltip::TooltipConfig instantTipCfg = ImGui::TimedTooltip::GetCurrentTooltipConfig();
                            instantTipCfg.hover_delay_cycles = 0;
                            instantTipCfg.max_display_cycles = 120;
                            const char* tipCodeMd = "Example snippet:\n\n```lua\nlocal x = 42\n```\n";

                            ImGui::TimedTooltip::ClearActiveTooltip();
                            setDebInput(40.0f, 40.0f, false, 0.0f);
                            for (int tf = 0; tf < 3; ++tf) {
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(480.0f, 220.0f), ImGuiCond_Always);
                                ImGui::Begin("V161TipNoCopyWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                ImGui::TimedTooltip::TextMDProxy(ImGui::GetID("##v161_tip_nocopy"), true, &instantTipCfg, "%s", tipCodeMd);
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }
                            ImGui::TimedTooltip::ClearActiveTooltip();
                            ImGui::SetDefaultMarkdownConfig(prevDefMd);

                            IMGEE_TEST_CHECK(tipCopyProbe.codeBlockCalls >= 1);
                            IMGEE_TEST_CHECK(tipCopyProbe.observedCopyBtn == false);
                            IMGEE_TEST_CHECK(probeMd.showCodeCopyButton == true); // Caller's default config untouched!
                        }

                        ImGui::ClearWheelGestureLock();
                        setDebInput(4.0f, 4.0f, false, 0.0f);
                        runDvDebFrame(1.0f / 60.0f, 760.0f, true);
                    }
                }

                // 7zq. v1.6.0 Pre-Finalization Polish: Discrete Wheel Ratchet, Proportional Slider Step,
                //      Opening-Click Pinned Tooltip Drag Guard, Knob Label Forgiveness & 8-Tooth Gear Bounds:
                {
                    auto setPolInput = [&](float x, float y, bool lmb, float wheel) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                        io.AddMousePosEvent(x, y);
                        io.AddMouseButtonEvent(0, lmb);
                        io.AddMouseWheelEvent(0.0f, wheel);
#else
                        io.MousePos = ImVec2(x, y);
                        io.MouseDown[0] = lmb;
                        io.MouseWheel = wheel;
#endif
                    };

                    // 1. Discrete Picker Wheel Ratchet (MouseWheelCombo, SelectPulldown, CycleItemOnMouseWheel, callback):
                    {
                        IMGEE_TEST_CHECK(ImGui::GetDiscreteWheelMinInterval() < 0.0f);
                        IMGEE_TEST_CHECK(ImGui::GetDiscreteWheelMinIntervalCallback() == nullptr);
                        IMGEE_TEST_CHECK(std::fabs(ImGui::GetEffectiveDiscreteWheelMinInterval()) < 0.0001f);

                        static const char* const kRatchetItems[5] = { "Alpha", "Beta", "Gamma", "Delta", "Epsilon" };
                        int ratchetComboIdx = 0;
                        int pullIdx  = 0;
                        int cycIdx   = 0;
                        ImVec2 comboPt(0.0f, 0.0f);
                        ImVec2 pullPt(0.0f, 0.0f);
                        ImVec2 cycPt(0.0f, 0.0f);
                        float postWheelResidual = 0.0f;

                        auto runRatchetFrame = [&](float dt, bool capturePts) {
                            io.DeltaTime = dt;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(420.0f, 320.0f), ImGuiCond_Always);
                            ImGui::Begin("V160RatchetWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot rSnap = StackSnapshot::Capture();

                            ImGui::SetNextItemWidth(160.0f);
                            (void)ImGui::MouseWheelCombo("RatchetCombo##7zq", &ratchetComboIdx, kRatchetItems, 5, -1, false);
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                comboPt = ImVec2(mn.x + 28.0f, (mn.y + mx.y) * 0.5f);
                            }

                            (void)ImGui::SelectPulldown("RatchetPull##7zq", &pullIdx, kRatchetItems, 5, nullptr, 160.0f);
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                pullPt = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                            }

                            (void)ImGui::Button("RatchetCycle##7zq", ImVec2(160.0f, 24.0f));
                            (void)ImGui::CycleItemOnMouseWheel(&cycIdx, 5, false);
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                cycPt = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                            }

                            postWheelResidual = io.MouseWheel;
                            rSnap.VerifyBalanced("V160RatchetWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        ImGui::ClearWheelGestureLock();
                        ImGui::ClearDiscreteWheelRatchet();
                        setPolInput(4.0f, 4.0f, false, 0.0f);
                        runRatchetFrame(1.0f / 60.0f, true);

                        // 1a. Default 0.0s effective interval: zero throttling (consecutive 0.05s flicks all step):
                        setPolInput(comboPt.x, comboPt.y, false, 0.0f);
                        runRatchetFrame(1.0f / 60.0f, false);
                        setPolInput(comboPt.x, comboPt.y, false, -1.0f);
                        runRatchetFrame(0.05f, false);
                        IMGEE_TEST_CHECK(ratchetComboIdx == 1);
                        setPolInput(comboPt.x, comboPt.y, false, -1.0f);
                        runRatchetFrame(0.05f, false);
                        IMGEE_TEST_CHECK(ratchetComboIdx == 2);

                        // 1b. Explicit 0.60s ratchet on MouseWheelCombo:
                        ratchetComboIdx = 0;
                        ImGui::SetDiscreteWheelMinInterval(0.60f);
                        ImGui::ClearWheelGestureLock();
                        ImGui::ClearDiscreteWheelRatchet();
                        IMGEE_TEST_CHECK(std::fabs(ImGui::GetEffectiveDiscreteWheelMinInterval() - 0.60f) < 0.0001f);

                        // Flick #1 steps immediately (0 -> 1):
                        setPolInput(comboPt.x, comboPt.y, false, -1.0f);
                        runRatchetFrame(0.10f, false);
                        IMGEE_TEST_CHECK(ratchetComboIdx == 1);
                        IMGEE_TEST_CHECK(std::fabs(postWheelResidual) < 0.0001f);

                        // 3 rapid same-direction ticks at 0.15s each (0.45s < 0.60s) -> suppressed AND wheel consumed!
                        for (int k = 0; k < 3; ++k) {
                            setPolInput(comboPt.x, comboPt.y, false, -1.0f);
                            runRatchetFrame(0.15f, false);
                            IMGEE_TEST_CHECK(ratchetComboIdx == 1);
                            IMGEE_TEST_CHECK(std::fabs(postWheelResidual) < 0.0001f);
                        }
                        // Next tick crosses 0.60s (0.45 + 0.20 = 0.65s) -> steps 1 -> 2:
                        setPolInput(comboPt.x, comboPt.y, false, -1.0f);
                        runRatchetFrame(0.20f, false);
                        IMGEE_TEST_CHECK(ratchetComboIdx == 2);

                        // Immediate 0ms (1/60s) opposite-direction reversal -> steps 2 -> 1 without waiting!
                        setPolInput(comboPt.x, comboPt.y, false, 1.0f);
                        runRatchetFrame(1.0f / 60.0f, false);
                        IMGEE_TEST_CHECK(ratchetComboIdx == 1);

                        // 1c. SelectPulldown (open popup) respects 0.60s ratchet & 0ms reversal:
                        ImGui::ClearWheelGestureLock();
                        ImGui::ClearDiscreteWheelRatchet();
                        setPolInput(pullPt.x, pullPt.y, false, 0.0f);
                        runRatchetFrame(1.0f / 60.0f, false);
                        // Open popup via click:
                        setPolInput(pullPt.x, pullPt.y, true, 0.0f);
                        runRatchetFrame(1.0f / 60.0f, false);
                        setPolInput(pullPt.x, pullPt.y, false, 0.0f);
                        runRatchetFrame(1.0f / 60.0f, false);
                        // Flick #1 down while hovering opener button -> 0 -> 1:
                        setPolInput(pullPt.x, pullPt.y, false, -1.0f);
                        runRatchetFrame(0.10f, false);
                        IMGEE_TEST_CHECK(pullIdx == 1);
                        // Rapid same-direction tick at +0.15s -> suppressed at 1:
                        setPolInput(pullPt.x, pullPt.y, false, -1.0f);
                        runRatchetFrame(0.15f, false);
                        IMGEE_TEST_CHECK(pullIdx == 1);
                        IMGEE_TEST_CHECK(std::fabs(postWheelResidual) < 0.0001f);
                        // Tick crossing >= 0.60s (+0.50s -> 0.65s) -> steps 1 -> 2:
                        setPolInput(pullPt.x, pullPt.y, false, -1.0f);
                        runRatchetFrame(0.50f, false);
                        IMGEE_TEST_CHECK(pullIdx == 2);
                        // Immediate opposite-direction flick -> reverses 2 -> 1 at 0ms:
                        setPolInput(pullPt.x, pullPt.y, false, 1.0f);
                        runRatchetFrame(1.0f / 60.0f, false);
                        IMGEE_TEST_CHECK(pullIdx == 1);
                        // Close popup by clicking outside:
                        setPolInput(4.0f, 4.0f, false, 0.0f);
                        runRatchetFrame(1.0f / 60.0f, false);
                        setPolInput(4.0f, 4.0f, true, 0.0f);
                        runRatchetFrame(1.0f / 60.0f, false);
                        setPolInput(4.0f, 4.0f, false, 0.0f);
                        runRatchetFrame(1.0f / 60.0f, false);

                        // 1d. CycleItemOnMouseWheel respects 0.60s ratchet & 0ms reversal + callback auto mode (-1.0f):
                        ImGui::ClearWheelGestureLock();
                        ImGui::ClearDiscreteWheelRatchet();
                        ImGui::SetDiscreteWheelMinIntervalCallback([]() -> float { return 0.60f; });
                        ImGui::SetDiscreteWheelMinInterval(-1.0f);
                        IMGEE_TEST_CHECK(std::fabs(ImGui::GetEffectiveDiscreteWheelMinInterval() - 0.60f) < 0.0001f);

                        setPolInput(cycPt.x, cycPt.y, false, 0.0f);
                        runRatchetFrame(1.0f / 60.0f, false);
                        setPolInput(cycPt.x, cycPt.y, false, -1.0f);
                        runRatchetFrame(0.10f, false);
                        IMGEE_TEST_CHECK(cycIdx == 1);
                        setPolInput(cycPt.x, cycPt.y, false, -1.0f);
                        runRatchetFrame(0.15f, false);
                        IMGEE_TEST_CHECK(cycIdx == 1);
                        setPolInput(cycPt.x, cycPt.y, false, -1.0f);
                        runRatchetFrame(0.50f, false);
                        IMGEE_TEST_CHECK(cycIdx == 2);
                        setPolInput(cycPt.x, cycPt.y, false, 1.0f);
                        runRatchetFrame(1.0f / 60.0f, false);
                        IMGEE_TEST_CHECK(cycIdx == 1);

                        // Explicit 0.0f overrides registered callback (disabled):
                        ImGui::SetDiscreteWheelMinInterval(0.0f);
                        IMGEE_TEST_CHECK(std::fabs(ImGui::GetEffectiveDiscreteWheelMinInterval()) < 0.0001f);

                        // Restore defaults cleanly:
                        ImGui::SetDiscreteWheelMinInterval(-1.0f);
                        ImGui::SetDiscreteWheelMinIntervalCallback(nullptr);
                        ImGui::ClearDiscreteWheelRatchet();
                        ImGui::ClearWheelGestureLock();
                        IMGEE_TEST_CHECK(std::fabs(ImGui::GetEffectiveDiscreteWheelMinInterval()) < 0.0001f);
                    }

                    // 2. Proportional float slider wheel_step <= 0.0f (2% of [v_min, v_max]) + explicit step invariance:
                    {
                        float autoVal    = 100.0f; // range [0, 200] -> 2% = 4.0f
                        float negAutoVal = 20.0f;  // range [10, 50] -> 2% = 0.8f
                        float expPctVal  = 0.50f;  // range [0.10, 1.00], explicit 0.05f -> 0.55f
                        ImVec2 s1Pt(0.0f, 0.0f);
                        ImVec2 s2Pt(0.0f, 0.0f);
                        ImVec2 s3Pt(0.0f, 0.0f);

                        auto runPropFrame = [&](bool capturePts) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(420.0f, 220.0f), ImGuiCond_Always);
                            ImGui::Begin("V160PropSliderWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot pSnap = StackSnapshot::Capture();

                            ImGui::SetNextItemWidth(160.0f);
                            (void)ImGui::MouseWheelSlider("AutoStep##7zq", &autoVal, 0.0f, 200.0f, "%.1f");
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                s1Pt = ImVec2(mn.x + 60.0f, (mn.y + mx.y) * 0.5f);
                            }

                            ImGui::SetNextItemWidth(180.0f);
                            (void)ImGui::SliderWithReset("NegAutoStep##7zq", &negAutoVal, 20.0f, 10.0f, 50.0f, "%.1f", 0, -1.0f);
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                s2Pt = ImVec2(mn.x + 60.0f, (mn.y + mx.y) * 0.5f);
                            }

                            ImGui::SetNextItemWidth(180.0f);
                            (void)ImGui::PercentSliderWithReset("ExplicitPct##7zq", &expPctVal, 0.72f, 0.10f, 1.00f, "%.0f%%", 0, 0.05f);
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                s3Pt = ImVec2(mn.x + 60.0f, (mn.y + mx.y) * 0.5f);
                            }

                            pSnap.VerifyBalanced("V160PropSliderWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        ImGui::ClearWheelGestureLock();
                        setPolInput(4.0f, 4.0f, false, 0.0f);
                        runPropFrame(true);

                        setPolInput(s1Pt.x, s1Pt.y, false, 0.0f);
                        runPropFrame(false);
                        setPolInput(s1Pt.x, s1Pt.y, false, 1.0f);
                        runPropFrame(false);
                        IMGEE_TEST_CHECK(std::fabs(autoVal - 104.0f) < 0.001f);

                        ImGui::ClearWheelGestureLock();
                        setPolInput(s2Pt.x, s2Pt.y, false, 0.0f);
                        runPropFrame(false);
                        setPolInput(s2Pt.x, s2Pt.y, false, 1.0f);
                        runPropFrame(false);
                        IMGEE_TEST_CHECK(std::fabs(negAutoVal - 20.8f) < 0.001f);

                        ImGui::ClearWheelGestureLock();
                        setPolInput(s3Pt.x, s3Pt.y, false, 0.0f);
                        runPropFrame(false);
                        setPolInput(s3Pt.x, s3Pt.y, false, 1.0f);
                        runPropFrame(false);
                        IMGEE_TEST_CHECK(std::fabs(expPctVal - 0.55f) < 0.001f);
                        ImGui::ClearWheelGestureLock();
                    }

                    // 3. Opening-Click Drag Jitter Guard for Click-Pinned Tooltips (opening_click_held):
                    {
                        ImGui::TimedTooltip::TooltipConfig pinCfg;
                        pinCfg.hover_delay_cycles  = 30;
                        pinCfg.max_display_cycles  = 600;
                        pinCfg.grace_period_cycles = 4;

                        ImVec2 linkPt(0.0f, 0.0f);
                        ImGuiID activeTip = 0;

                        auto runPinGuardFrame = [&](bool capturePt) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(320.0f, 180.0f), ImGuiCond_Always);
                            ImGui::Begin("V160PinGuardWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot gSnap = StackSnapshot::Capture();

                            ImGui::TextLink("PinGuardLink##7zq");
                            if (capturePt) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                linkPt = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::Text(&pinCfg, "Pinned guard tooltip");
                            activeTip = ImGui::TimedTooltip::GetActiveTooltipID();

                            gSnap.VerifyBalanced("V160PinGuardWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        ImGui::TimedTooltip::ClearActiveTooltip();
                        setPolInput(4.0f, 4.0f, false, 0.0f);
                        runPinGuardFrame(true);
                        IMGEE_TEST_CHECK(activeTip == 0);

                        // Move onto link and press LMB down -> opens pinned tooltip with opening_click_held = true:
                        setPolInput(linkPt.x, linkPt.y, false, 0.0f);
                        runPinGuardFrame(false);
                        setPolInput(linkPt.x, linkPt.y, true, 0.0f);
                        runPinGuardFrame(false);
                        IMGEE_TEST_CHECK(activeTip != 0);

                        // Simulate VR trigger-release tremor (> 6px drag while LMB is STILL held from opening click):
                        setPolInput(linkPt.x + 14.0f, linkPt.y + 8.0f, true, 0.0f);
                        runPinGuardFrame(false);
                        IMGEE_TEST_CHECK(ImGui::IsMouseDragging(0));
                        IMGEE_TEST_CHECK(activeTip != 0); // MUST survive opening-click drag jitter!

                        setPolInput(linkPt.x + 22.0f, linkPt.y + 12.0f, true, 0.0f);
                        runPinGuardFrame(false);
                        IMGEE_TEST_CHECK(activeTip != 0);

                        // Release LMB and move away -> stays pinned (and clears opening_click_held):
                        setPolInput(linkPt.x + 60.0f, linkPt.y + 40.0f, false, 0.0f);
                        runPinGuardFrame(false);
                        IMGEE_TEST_CHECK(activeTip != 0);

                        // Later, press LMB elsewhere and drag -> MUST dismiss cleanly now that opening_click_held is false!
                        setPolInput(linkPt.x + 60.0f, linkPt.y + 40.0f, true, 0.0f);
                        runPinGuardFrame(false);
                        setPolInput(linkPt.x + 80.0f, linkPt.y + 50.0f, true, 0.0f);
                        runPinGuardFrame(false);
                        IMGEE_TEST_CHECK(activeTip == 0);

                        setPolInput(4.0f, 4.0f, false, 0.0f);
                        runPinGuardFrame(false);
                        ImGui::TimedTooltip::ClearActiveTooltip();
                    }

                    // 4. Knob Stacked label_rect +-3px Vertical Forgiveness (never slips into dial_held):
                    {
                        float knobVal = 0.50f;
                        ImVec2 knobMin(0.0f, 0.0f);
                        ImVec2 knobMax(0.0f, 0.0f);
                        float labelH = 0.0f;
                        ImGuiMouseCursor hoveredCursor = ImGuiMouseCursor_Arrow;

                        auto runKnobForgiveFrame = [&](bool captureGeo) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(280.0f, 180.0f), ImGuiCond_Always);
                            ImGui::Begin("V160KnobForgiveWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot kSnap = StackSnapshot::Capture();

                            (void)ImGui::Knob("MSTR##7zq_knob", &knobVal, 0.0f, 1.0f, "%.0f%%",
                                              20.0f, 0.0f, ImGuiKnobFlags_ValueBelow);
                            if (captureGeo) {
                                knobMin = ImGui::GetItemRectMin();
                                knobMax = ImGui::GetItemRectMax();
                                labelH  = ImGui::CalcTextSize("MSTR").y;
                            }
                            hoveredCursor = ImGui::GetMouseCursor();

                            kSnap.VerifyBalanced("V160KnobForgiveWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        setPolInput(4.0f, 4.0f, false, 0.0f);
                        runKnobForgiveFrame(true);

                        // Hover 2px below the stacked label bottom (inside ItemInnerSpacing gap, above dial top):
                        const float kCenterX = (knobMin.x + knobMax.x) * 0.5f;
                        const float kForgiveY = knobMin.y + labelH + 2.0f;
                        setPolInput(kCenterX, kForgiveY, false, 0.0f);
                        runKnobForgiveFrame(false);
                        IMGEE_TEST_CHECK(hoveredCursor == ImGuiMouseCursor_Hand);

                        // Press & drag horizontally starting at kForgiveY -> MUST NOT turn knob!
                        setPolInput(kCenterX, kForgiveY, true, 0.0f);
                        runKnobForgiveFrame(false);
                        setPolInput(kCenterX + 30.0f, kForgiveY, true, 0.0f);
                        runKnobForgiveFrame(false);
                        IMGEE_TEST_CHECK(std::fabs(knobVal - 0.50f) < 0.001f);

                        // Release, then grab on the actual circular dial center -> MUST turn knob!
                        setPolInput(kCenterX, kForgiveY, false, 0.0f);
                        runKnobForgiveFrame(false);
                        const float kDialY = knobMin.y + labelH + ImGui::GetStyle().ItemInnerSpacing.y + 20.0f;
                        setPolInput(kCenterX, kDialY, false, 0.0f);
                        runKnobForgiveFrame(false);
                        IMGEE_TEST_CHECK(hoveredCursor == ImGuiMouseCursor_ResizeEW);
                        setPolInput(kCenterX, kDialY, true, 0.0f);
                        runKnobForgiveFrame(false);
                        setPolInput(kCenterX + 30.0f, kDialY, true, 0.0f);
                        runKnobForgiveFrame(false);
                        IMGEE_TEST_CHECK(knobVal > 0.55f);

                        setPolInput(4.0f, 4.0f, false, 0.0f);
                        runKnobForgiveFrame(false);
                    }

                    // 5. 8-Tooth "gear" Icon Bounds Verification (matches updated 8-tooth geometry):
                    {
                        float gMin = 0.0f, gMax = 0.0f;
                        ImGui::GetVectorIconHorizontalBounds("gear", gMin, gMax);
                        IMGEE_TEST_CHECK(std::fabs(gMin - 0.074f) < 0.001f);
                        IMGEE_TEST_CHECK(std::fabs(gMax - 0.926f) < 0.001f);
                    }
                }

                // 7zr. Click-to-Toggle Tooltips on AdjustItemOnMouseWheel Passive Items & Composite Control Labels:
                {
                    auto setLblInput = [&](float x, float y, bool lmb) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                        io.AddMousePosEvent(x, y);
                        io.AddMouseButtonEvent(0, lmb);
#else
                        io.MousePos = ImVec2(x, y);
                        io.MouseDown[0] = lmb;
#endif
                    };

                    ImGui::TimedTooltip::TooltipConfig lblCfg;
                    lblCfg.hover_delay_cycles  = 60; // High dwell so only explicit clicks open the tooltip in 1 frame
                    lblCfg.max_display_cycles  = 600;
                    lblCfg.grace_period_cycles = 4;

                    // 1. Passive Button + AdjustItemOnMouseWheel (float & int) toggles & pins tooltip;
                    //    clicking the interactive track of MouseWheelSlider does NOT toggle its tooltip:
                    {
                        float comFreq = 121.500f;
                        int   xpdrCh  = 1200;
                        float trkVal  = 0.50f;
                        ImVec2 btnFPt(0.0f, 0.0f);
                        ImVec2 btnIPt(0.0f, 0.0f);
                        ImVec2 trkPt(0.0f, 0.0f);
                        ImGuiID activeTip = 0;

                        auto runPassiveFrame = [&](bool capturePts) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(420.0f, 220.0f), ImGuiCond_Always);
                            ImGui::Begin("V160PassiveAdjustWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot paSnap = StackSnapshot::Capture();

                            (void)ImGui::Button("COM1 Active##7zr", ImVec2(140.0f, 24.0f));
                            (void)ImGui::AdjustItemOnMouseWheel(&comFreq, 118.0f, 136.975f, 0.025f);
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                btnFPt = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::Text(&lblCfg, "COM1 active frequency");

                            (void)ImGui::Button("XPDR Code##7zr", ImVec2(140.0f, 24.0f));
                            (void)ImGui::AdjustItemOnMouseWheel(&xpdrCh, 0, 7777, 1.0f);
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                btnIPt = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::Text(&lblCfg, "Transponder squawk code");

                            ImGui::SetNextItemWidth(140.0f);
                            (void)ImGui::MouseWheelSlider("TrackOnly##7zr", &trkVal, 0.0f, 1.0f, "%.2f");
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                trkPt = ImVec2(mn.x + 70.0f, (mn.y + mx.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::Text(&lblCfg, "Track slider tooltip");

                            activeTip = ImGui::TimedTooltip::GetActiveTooltipID();
                            paSnap.VerifyBalanced("V160PassiveAdjustWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        ImGui::TimedTooltip::ClearActiveTooltip();
                        setLblInput(4.0f, 4.0f, false);
                        runPassiveFrame(true);
                        IMGEE_TEST_CHECK(activeTip == 0);

                        // Click COM1 Active (float AdjustItemOnMouseWheel) -> opens & pins across (-FLT_MAX, -FLT_MAX):
                        setLblInput(btnFPt.x, btnFPt.y, false);
                        runPassiveFrame(false);
                        setLblInput(btnFPt.x, btnFPt.y, true);
                        runPassiveFrame(false);
                        IMGEE_TEST_CHECK(activeTip != 0);
                        setLblInput(btnFPt.x, btnFPt.y, false);
                        runPassiveFrame(false);
                        IMGEE_TEST_CHECK(activeTip != 0);
                        setLblInput(-FLT_MAX, -FLT_MAX, false);
                        runPassiveFrame(false);
                        IMGEE_TEST_CHECK(activeTip != 0);
                        // Second click toggles OFF:
                        setLblInput(btnFPt.x, btnFPt.y, false);
                        runPassiveFrame(false);
                        setLblInput(btnFPt.x, btnFPt.y, true);
                        runPassiveFrame(false);
                        IMGEE_TEST_CHECK(activeTip == 0);
                        setLblInput(btnFPt.x, btnFPt.y, false);
                        runPassiveFrame(false);

                        // Click XPDR Code (int AdjustItemOnMouseWheel) -> opens & toggles OFF:
                        setLblInput(btnIPt.x, btnIPt.y, false);
                        runPassiveFrame(false);
                        setLblInput(btnIPt.x, btnIPt.y, true);
                        runPassiveFrame(false);
                        IMGEE_TEST_CHECK(activeTip != 0);
                        setLblInput(btnIPt.x, btnIPt.y, false);
                        runPassiveFrame(false);
                        setLblInput(btnIPt.x, btnIPt.y, true);
                        runPassiveFrame(false);
                        IMGEE_TEST_CHECK(activeTip == 0);
                        setLblInput(btnIPt.x, btnIPt.y, false);
                        runPassiveFrame(false);

                        // Click interactive track of MouseWheelSlider -> MUST NOT toggle tooltip:
                        setLblInput(trkPt.x, trkPt.y, false);
                        runPassiveFrame(false);
                        setLblInput(trkPt.x, trkPt.y, true);
                        runPassiveFrame(false);
                        IMGEE_TEST_CHECK(activeTip == 0);
                        setLblInput(trkPt.x, trkPt.y, false);
                        runPassiveFrame(false);
                        IMGEE_TEST_CHECK(activeTip == 0);
                        ImGui::TimedTooltip::ClearActiveTooltip();
                    }

                    // 2. Right-hand label click-to-toggle + Hand cursor across all 8 single & composite wheel controls:
                    {
                        static const char* const kLblComboItems[3] = { "NAV1", "NAV2", "GPS" };
                        float vSldF  = 0.25f;
                        float vPct   = 0.70f;
                        float vDrgF  = 15.0f;
                        int   vCmb   = 0;
                        float vRstS  = 0.80f; // Modified away from 0.50f default so reset button is actionable
                        float vRstP  = 0.60f;
                        float vRstD  = 29.92f;
                        int   vRstC  = 1;

                        ImVec2 labelPts[8];
                        ImVec2 comboBoxPt(0.0f, 0.0f);
                        ImVec2 resetBtnPt(0.0f, 0.0f);
                        ImGuiMouseCursor hoveredCur = ImGuiMouseCursor_Arrow;
                        ImGuiID activeTip = 0;

                        auto runLabelsFrame = [&](bool capturePts) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(480.0f, 360.0f), ImGuiCond_Always);
                            ImGui::Begin("V160LabelToggleWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot ltSnap = StackSnapshot::Capture();

                            const float w = 120.0f;
                            auto captureLabel = [&](int idx) {
                                if (!capturePts) return;
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                labelPts[idx] = ImVec2(mx.x - 18.0f, (mn.y + mx.y) * 0.5f);
                            };

                            // 0: MouseWheelSlider
                            ImGui::SetNextItemWidth(w);
                            (void)ImGui::MouseWheelSlider("Elevator Trim##7zr", &vSldF, -1.0f, 1.0f, "%.2f");
                            captureLabel(0);
                            ImGui::TimedTooltip::Text(&lblCfg, "Tip0 Elevator Trim");

                            // 1: PercentSlider
                            ImGui::SetNextItemWidth(w);
                            (void)ImGui::PercentSlider("HUD Brightness##7zr", &vPct, 0.0f, 1.0f);
                            captureLabel(1);
                            ImGui::TimedTooltip::Text(&lblCfg, "Tip1 HUD Brightness");

                            // 2: MouseWheelDrag
                            ImGui::SetNextItemWidth(w);
                            (void)ImGui::MouseWheelDrag("Flaps Position##7zr", &vDrgF, 1.0f, 0.0f, 40.0f, "%.0f");
                            captureLabel(2);
                            ImGui::TimedTooltip::Text(&lblCfg, "Tip2 Flaps Position");

                            // 3: MouseWheelCombo
                            ImGui::SetNextItemWidth(w);
                            (void)ImGui::MouseWheelCombo("Nav Source##7zr", &vCmb, kLblComboItems, 3);
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                comboBoxPt = ImVec2(mn.x + 24.0f, (mn.y + mx.y) * 0.5f);
                            }
                            captureLabel(3);
                            ImGui::TimedTooltip::Text(&lblCfg, "Tip3 Nav Source");

                            // 4: SliderWithReset
                            ImGui::SetNextItemWidth(w);
                            (void)ImGui::SliderWithReset("Rudder Trim##7zr", &vRstS, 0.50f, 0.0f, 1.0f, "%.2f");
                            if (capturePts) {
                                ImVec2 mn = ImGui::GetItemRectMin();
                                ImVec2 mx = ImGui::GetItemRectMax();
                                float btnH = ImGui::GetFrameHeight();
                                resetBtnPt = ImVec2(mn.x + w - btnH * 0.5f, (mn.y + mx.y) * 0.5f);
                            }
                            captureLabel(4);
                            ImGui::TimedTooltip::Text(&lblCfg, "Tip4 Rudder Trim");

                            // 5: PercentSliderWithReset
                            ImGui::SetNextItemWidth(w);
                            (void)ImGui::PercentSliderWithReset("Panel Dimmer##7zr", &vRstP, 0.80f, 0.10f, 1.00f);
                            captureLabel(5);
                            ImGui::TimedTooltip::Text(&lblCfg, "Tip5 Panel Dimmer");

                            // 6: DragWithReset
                            ImGui::SetNextItemWidth(w);
                            (void)ImGui::DragWithReset("Baro Pressure##7zr", &vRstD, 29.92f, 0.01f, 28.0f, 31.5f, "%.2f");
                            captureLabel(6);
                            ImGui::TimedTooltip::Text(&lblCfg, "Tip6 Baro Pressure");

                            // 7: ComboWithReset
                            ImGui::SetNextItemWidth(w);
                            (void)ImGui::ComboWithReset("Transponder##7zr", &vRstC, 0, kLblComboItems, 3);
                            captureLabel(7);
                            ImGui::TimedTooltip::Text(&lblCfg, "Tip7 Transponder");

                            hoveredCur = ImGui::GetMouseCursor();
                            activeTip  = ImGui::TimedTooltip::GetActiveTooltipID();
                            ltSnap.VerifyBalanced("V160LabelToggleWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        ImGui::TimedTooltip::ClearActiveTooltip();
                        setLblInput(4.0f, 4.0f, false);
                        runLabelsFrame(true);

                        for (int idx = 0; idx < 8; ++idx) {
                            // Hover label -> Hand cursor:
                            setLblInput(labelPts[idx].x, labelPts[idx].y, false);
                            runLabelsFrame(false);
                            IMGEE_TEST_CHECK(hoveredCur == ImGuiMouseCursor_Hand);

                            // Click label -> opens & pins tooltip (survives (-FLT_MAX, -FLT_MAX)):
                            setLblInput(labelPts[idx].x, labelPts[idx].y, true);
                            runLabelsFrame(false);
                            IMGEE_TEST_CHECK(activeTip != 0);
                            setLblInput(labelPts[idx].x, labelPts[idx].y, false);
                            runLabelsFrame(false);
                            IMGEE_TEST_CHECK(activeTip != 0);
                            setLblInput(-FLT_MAX, -FLT_MAX, false);
                            runLabelsFrame(false);
                            IMGEE_TEST_CHECK(activeTip != 0);

                            // Second click on label -> toggles OFF cleanly:
                            setLblInput(labelPts[idx].x, labelPts[idx].y, false);
                            runLabelsFrame(false);
                            setLblInput(labelPts[idx].x, labelPts[idx].y, true);
                            runLabelsFrame(false);
                            IMGEE_TEST_CHECK(activeTip == 0);
                            setLblInput(labelPts[idx].x, labelPts[idx].y, false);
                            runLabelsFrame(false);
                        }

                        // Clicking combo box itself opens popup (does NOT toggle tooltip):
                        setLblInput(comboBoxPt.x, comboBoxPt.y, false);
                        runLabelsFrame(false);
                        setLblInput(comboBoxPt.x, comboBoxPt.y, true);
                        runLabelsFrame(false);
                        setLblInput(comboBoxPt.x, comboBoxPt.y, false);
                        runLabelsFrame(false);
                        IMGEE_TEST_CHECK(activeTip == 0);
                        // Dismiss open combo popup by clicking outside:
                        setLblInput(4.0f, 4.0f, true);
                        runLabelsFrame(false);
                        setLblInput(4.0f, 4.0f, false);
                        runLabelsFrame(false);

                        // Clicking SliderWithReset [↺] resets vRstS to 0.50f (does NOT open outer slider tooltip):
                        setLblInput(resetBtnPt.x, resetBtnPt.y, false);
                        runLabelsFrame(false);
                        setLblInput(resetBtnPt.x, resetBtnPt.y, true);
                        runLabelsFrame(false);
                        setLblInput(resetBtnPt.x, resetBtnPt.y, false);
                        runLabelsFrame(false);
                        IMGEE_TEST_CHECK(std::fabs(vRstS - 0.50f) < 0.001f);
                        IMGEE_TEST_CHECK(activeTip == 0);

                        setLblInput(4.0f, 4.0f, false);
                        runLabelsFrame(false);
                        ImGui::TimedTooltip::ClearActiveTooltip();
                    }
                }

                // 7zs. ImGee v1.6.1 Markdown Proportional Headings, <!-- doc-style --> & <!-- vspace -->:
                {
                    IMGEE_TEST_CHECK(IMGEE_VERSION_NUM >= 10601);
                    IMGEE_TEST_CHECK(std::string(IMGEE_VERSION).size() >= 5);

                    // 1. Backward-compatible 2-field aggregate initialization of MarkdownHeadingFormat:
                    {
                        ImGui::MarkdownHeadingFormat legacyFmt = { atlasFonts.bold16, true };
                        IMGEE_TEST_CHECK(legacyFmt.font == atlasFonts.bold16);
                        IMGEE_TEST_CHECK(legacyFmt.separator == true);
                        IMGEE_TEST_CHECK(std::fabs(legacyFmt.scale) < 0.0001f);
                        IMGEE_TEST_CHECK(legacyFmt.spaceBefore < 0.0f);

                        ImGui::MarkdownConfig propCfg;
                        propCfg.ApplyProportionalHeadings(atlasFonts.bold16, 1.60f, 1.30f, 1.15f, 1.00f);
                        IMGEE_TEST_CHECK(propCfg.boldFont == atlasFonts.bold16);
                        IMGEE_TEST_CHECK(propCfg.headingFormats[0].font == atlasFonts.bold16);
                        IMGEE_TEST_CHECK(std::fabs(propCfg.headingFormats[0].scale - 1.60f) < 0.0001f);
                        IMGEE_TEST_CHECK(std::fabs(propCfg.headingFormats[1].scale - 1.30f) < 0.0001f);
                        IMGEE_TEST_CHECK(std::fabs(propCfg.headingFormats[2].scale - 1.15f) < 0.0001f);
                        IMGEE_TEST_CHECK(std::fabs(propCfg.headingFormats[3].scale - 1.00f) < 0.0001f);
                    }

                    // Helper to measure rendered height of a Markdown document at a given window font scale:
                    auto measureMdHeight = [&](const char* mdText, const ImGui::MarkdownConfig& cfg, float winScale, float* outLineH = nullptr) -> float {
                        float measuredH = 0.0f;
                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(520.0f, 900.0f), ImGuiCond_Always);
                        ImGui::Begin("V161MarkdownMeasureWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                        ImGui::ImGeeCompat::PushFont(atlasFonts.regular16);
                        ImGui::ImGeeCompat::SetWindowFontScale(winScale);
                        if (outLineH) *outLineH = ImGui::GetTextLineHeight();
                        StackSnapshot mSnap = StackSnapshot::Capture();
                        const float y0 = ImGui::GetCursorScreenPos().y;
                        ImGui::Markdown::Render(mdText, std::strlen(mdText), cfg);
                        const float y1 = ImGui::GetCursorScreenPos().y;
                        measuredH = y1 - y0;
                        mSnap.VerifyBalanced("V161MarkdownMeasureWin");
                        ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
                        ImGui::PopFont();
                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();
                        return measuredH;
                    };

                    // 2. Proportional heading scale (with nullptr font fallback to boldFont / ambient font) & zoom composition:
                    {
                        ImGui::MarkdownConfig baseCfg;
                        baseCfg.regularFont = atlasFonts.regular16;
                        baseCfg.boldFont    = atlasFonts.bold16;
                        baseCfg.italicFont  = atlasFonts.regular16;
                        for (int hi = 0; hi < ImGui::MarkdownConfig::NUMHEADINGS; ++hi) {
                            baseCfg.headingFormats[hi].separator = false;
                        }

                        ImGui::MarkdownConfig scaledCfg = baseCfg;
                        scaledCfg.ApplyProportionalHeadings(nullptr, 1.80f, 1.40f, 1.15f, 1.00f);

                        const char* h1Doc = "# Proportional *Title*\n";
                        const float hBase1x   = measureMdHeight(h1Doc, baseCfg,   1.0f);
                        const float hScaled1x = measureMdHeight(h1Doc, scaledCfg, 1.0f);
                        const float hScaled15 = measureMdHeight(h1Doc, scaledCfg, 1.5f);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                        // On ImGui v1.92+, scale=1.80 makes H1 significantly taller than 1.0x body, and 1.5x zoom scales it proportionally:
                        IMGEE_TEST_CHECK(hScaled1x > hBase1x * 1.45f);
                        IMGEE_TEST_CHECK(hScaled15 > hScaled1x * 1.35f);
#else
                        // On ImGui < 1.92, graceful fallback renders cleanly without crashes or stack imbalance:
                        IMGEE_TEST_CHECK(hBase1x > 0.0f && hScaled1x > 0.0f && hScaled15 > 0.0f);
#endif
                        // Direct spaceBefore on H2 adds exact top breathing room (scaled by zoom):
                        ImGui::MarkdownConfig spCfg = baseCfg;
                        spCfg.headingFormats[1].spaceBefore = 20.0f;
                        const char* twoSecDoc = "Intro line.\n\n## Second Section\n";
                        const float hNoSp   = measureMdHeight(twoSecDoc, baseCfg, 1.0f);
                        const float hSp1x   = measureMdHeight(twoSecDoc, spCfg,   1.0f);
                        const float hNoSp15 = measureMdHeight(twoSecDoc, baseCfg, 1.5f);
                        const float hSp15   = measureMdHeight(twoSecDoc, spCfg,   1.5f);
                        IMGEE_TEST_CHECK(std::fabs((hSp1x - hNoSp) - 20.0f) < 1.5f);
                        IMGEE_TEST_CHECK(std::fabs((hSp15 - hNoSp15) - 30.0f) < 2.0f);
                    }

                    // 3. <!-- doc-style: ... -->, preset=reference, -ui vs -pdf filtering, clamping,
                    //    start-of-doc guard, and zero mutation/leakage of caller MarkdownConfig:
                    {
                        ImGui::MarkdownConfig callerCfg;
                        callerCfg.regularFont = atlasFonts.regular16;
                        callerCfg.boldFont    = atlasFonts.bold16;
                        for (int hi = 0; hi < ImGui::MarkdownConfig::NUMHEADINGS; ++hi) {
                            callerCfg.headingFormats[hi].separator = false;
                        }

                        const char* plainDoc = "# Top Heading\n\nBody.\n\n## Section Two\n\nMore.\n\n### Sub Three\n\n#### Entry Four\n";
                        const char* refDoc   =
                            "<!-- doc-style: preset=reference -->\n"
                            "# Top Heading\n\nBody.\n\n## Section Two\n\nMore.\n\n### Sub Three\n\n#### Entry Four\n";
                        const char* uiVsPdfDoc =
                            "<!-- doc-style: preset=reference h2-space=10 -->\n"
                            "<!-- doc-style-pdf: h2-space=80 h3-space=80 -->\n"
                            "<!-- doc-style-ui: h2-space=30 -->\n"
                            "# Top Heading\n\nBody.\n\n## Section Two\n\nMore.\n\n### Sub Three\n\n#### Entry Four\n";
                        const char* pdfOnlyDoc =
                            "<!-- doc-style-pdf: preset=reference h2-space=80 -->\n"
                            "# Top Heading\n\nBody.\n\n## Section Two\n\nMore.\n\n### Sub Three\n\n#### Entry Four\n";
                        const char* clampedDoc =
                            "<!-- doc-style: h2-space=999 h1-scale=99 h4-scale=0.1 -->\n"
                            "# Top Heading\n\nBody.\n\n## Section Two\n\nMore.\n\n### Sub Three\n\n#### Entry Four\n";

                        const float hPlainBefore = measureMdHeight(plainDoc, callerCfg, 1.0f);
                        const float hRef         = measureMdHeight(refDoc, callerCfg, 1.0f);
                        const float hUiVsPdf     = measureMdHeight(uiVsPdfDoc, callerCfg, 1.0f);
                        const float hPdfOnly     = measureMdHeight(pdfOnlyDoc, callerCfg, 1.0f);
                        const float hClamped     = measureMdHeight(clampedDoc, callerCfg, 1.0f);
                        const float hPlainAfter  = measureMdHeight(plainDoc, callerCfg, 1.0f);

                        // preset=reference adds h2(16)+h3(12)+h4(8)=36px breathing room (+ scaled headings on v1.92+)
                        IMGEE_TEST_CHECK(hRef > hPlainBefore + 30.0f);
                        // doc-style-ui h2-space=30 overrides preset h2-space=16 (+14px), while doc-style-pdf 80 is ignored!
                        IMGEE_TEST_CHECK(std::fabs((hUiVsPdf - hRef) - 14.0f) < 1.5f);
                        // doc-style-pdf alone produces exact baseline height (ignored by ImGui)
                        IMGEE_TEST_CHECK(std::fabs(hPdfOnly - hPlainBefore) < 0.5f);
                        // Clamping keeps h2-space <= 120px and h1-scale <= 4.0x (never 999px / 99x!)
                        IMGEE_TEST_CHECK(hClamped > hPlainBefore + 110.0f && hClamped < hPlainBefore + 320.0f);
                        // Direct ApplyDocStyleDirective clamping check:
                        {
                            ImGui::MarkdownConfig clampTestCfg = callerCfg;
                            const char* rawClamp = "h2-space=999 h3-space=-5 h1-scale=99 h4-scale=0.1";
                            ImGui::MarkdownDetail::ApplyDocStyleDirective(rawClamp, std::strlen(rawClamp), clampTestCfg, callerCfg);
                            IMGEE_TEST_CHECK(std::fabs(clampTestCfg.headingFormats[1].spaceBefore - 120.0f) < 0.001f);
                            IMGEE_TEST_CHECK(std::fabs(clampTestCfg.headingFormats[2].spaceBefore - 0.0f)   < 0.001f);
                            IMGEE_TEST_CHECK(std::fabs(clampTestCfg.headingFormats[0].scale       - 4.0f)   < 0.001f);
                            IMGEE_TEST_CHECK(std::fabs(clampTestCfg.headingFormats[3].scale       - 0.5f)   < 0.001f);
                        }
                        // Zero mutation / leakage into caller's MarkdownConfig!
                        for (int hi = 0; hi < ImGui::MarkdownConfig::NUMHEADINGS; ++hi) {
                            IMGEE_TEST_CHECK(std::fabs(callerCfg.headingFormats[hi].scale) < 0.0001f);
                            IMGEE_TEST_CHECK(callerCfg.headingFormats[hi].spaceBefore < 0.0f);
                        }
                        IMGEE_TEST_CHECK(std::fabs(hPlainAfter - hPlainBefore) < 0.5f);

                        // Leading <!-- doc-style --> before line-1 # Title MUST NOT add h1-space above Top Heading:
                        const char* singleH1Plain  = "# Only Title\n";
                        const char* singleH1Styled = "<!-- doc-style: h1-space=50 -->\n# Only Title\n";
                        const float hSinglePlain   = measureMdHeight(singleH1Plain, callerCfg, 1.0f);
                        const float hSingleStyled  = measureMdHeight(singleH1Styled, callerCfg, 1.0f);
                        IMGEE_TEST_CHECK(std::fabs(hSingleStyled - hSinglePlain) < 0.5f);
                    }

                    // 4. <!-- vspace -->, <!-- vspace: N -->, <!-- vspace-ui -->, <!-- vspace-pdf --> & clamping:
                    {
                        ImGui::MarkdownConfig vsCfg;
                        vsCfg.regularFont = atlasFonts.regular16;

                        float lineH1x = 0.0f;
                        const char* baseVs  = "Line A\nLine B\n";
                        const char* autoVs  = "Line A\n<!-- vspace -->\nLine B\n";
                        const char* px16Vs  = "Line A\n<!-- vspace: 16 -->\nLine B\n";
                        const char* ui24Vs  = "Line A\n<!-- vspace-ui: 24 -->\nLine B\n";
                        const char* pdf50Vs = "Line A\n<!-- vspace-pdf: 50 -->\nLine B\n";
                        const char* clampVs = "Line A\n<!-- vspace: 999 -->\nLine B\n";

                        const float hBase1x  = measureMdHeight(baseVs,  vsCfg, 1.0f, &lineH1x);
                        const float hAuto1x  = measureMdHeight(autoVs,  vsCfg, 1.0f);
                        const float hPx16_1x = measureMdHeight(px16Vs,  vsCfg, 1.0f);
                        const float hUi24_1x = measureMdHeight(ui24Vs,  vsCfg, 1.0f);
                        const float hPdf50   = measureMdHeight(pdf50Vs, vsCfg, 1.0f);
                        const float hClamp1x = measureMdHeight(clampVs, vsCfg, 1.0f);

                        const float hBase15  = measureMdHeight(baseVs,  vsCfg, 1.5f);
                        const float hPx16_15 = measureMdHeight(px16Vs,  vsCfg, 1.5f);

                        IMGEE_TEST_CHECK(std::fabs((hAuto1x  - hBase1x) - lineH1x) < 1.0f);
                        IMGEE_TEST_CHECK(std::fabs((hPx16_1x - hBase1x) - 16.0f)   < 1.0f);
                        IMGEE_TEST_CHECK(std::fabs((hUi24_1x - hBase1x) - 24.0f)   < 1.0f);
                        IMGEE_TEST_CHECK(std::fabs(hPdf50 - hBase1x)               < 0.5f);
                        IMGEE_TEST_CHECK(std::fabs((hClamp1x - hBase1x) - 200.0f)  < 1.0f);
                        IMGEE_TEST_CHECK(std::fabs((hPx16_15 - hBase15) - 24.0f)   < 1.5f);
                    }

                    // 5. ImGui v1.92+: style.FontSizeBase (13px default) vs active/regular font LegacySize (16px):
                    //    GetBodyFontBaseSize must prefer LegacySize (16px) so GetActiveBodyZoomScale == 1.0f
                    //    and proportional H1-H4 scale off 16px (never shrinking below body size)!
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                    {
                        const float savedStyleBase = ImGui::GetStyle().FontSizeBase;
                        ImGui::GetStyle().FontSizeBase = 13.0f;

                        struct HeadingSizeProbe {
                            float sizes[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                        };
                        auto runLegacySizeCheck = [&](ImFont* regFont) {
                            HeadingSizeProbe probe;
                            ImGui::MarkdownConfig lsCfg;
                            lsCfg.regularFont = regFont;
                            lsCfg.boldFont    = atlasFonts.bold16;
                            lsCfg.userData    = &probe;
                            lsCfg.ApplyProportionalHeadings(atlasFonts.bold16, 1.50f, 1.15f, 1.04f, 1.00f);
                            for (int hi = 0; hi < ImGui::MarkdownConfig::NUMHEADINGS; ++hi) {
                                lsCfg.headingFormats[hi].separator = false;
                            }
                            lsCfg.formatCallback = [](const ImGui::MarkdownFormatInfo& info, bool start) {
                                ImGui::defaultMarkdownFormatCallback(info, start);
                                if (start && info.type == ImGui::MarkdownFormatType::HEADING &&
                                    info.level >= 1 && info.level <= 4 && info.config && info.config->userData) {
                                    HeadingSizeProbe* p = static_cast<HeadingSizeProbe*>(info.config->userData);
                                    p->sizes[info.level - 1] = ImGui::GetFontSize();
                                }
                            };

                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(480.0f, 400.0f), ImGuiCond_Always);
                            ImGui::Begin("V161LegacyBaseWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            ImGui::ImGeeCompat::PushFont(atlasFonts.regular16);
                            ImGui::ImGeeCompat::SetWindowFontScale(1.0f);

                            IMGEE_TEST_CHECK(std::fabs(ImGui::MarkdownDetail::GetBodyFontBaseSize(regFont) - 16.0f) < 0.01f);
                            IMGEE_TEST_CHECK(std::fabs(ImGui::MarkdownDetail::GetActiveBodyZoomScale(regFont) - 1.0f) < 0.01f);

                            const char* hsDoc = "# H1\n\n## H2\n\n### H3\n\n#### H4\n";
                            StackSnapshot lsSnap = StackSnapshot::Capture();
                            ImGui::Markdown::Render(hsDoc, std::strlen(hsDoc), lsCfg);
                            lsSnap.VerifyBalanced("V161LegacyBaseWin");

                            ImGui::PopFont();
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();

                            // ImGui v1.92+ rounds font sizes to integer pixels via GetRoundedFontSize():
                            // 16*1.50=24.0 -> 24, 16*1.15=18.4 -> 18, 16*1.04=16.64 -> 17, 16*1.00=16.0 -> 16
                            // (vs buggy 13px base which would produce 20, 15, 14, 13).
                            IMGEE_TEST_CHECK(std::fabs(probe.sizes[0] - 24.0f)  < 0.6f);
                            IMGEE_TEST_CHECK(std::fabs(probe.sizes[1] - 18.4f)  < 0.6f);
                            IMGEE_TEST_CHECK(std::fabs(probe.sizes[2] - 16.64f) < 0.6f);
                            IMGEE_TEST_CHECK(std::fabs(probe.sizes[3] - 16.0f)  < 0.6f);
                            IMGEE_TEST_CHECK(probe.sizes[0] > probe.sizes[1]);
                            IMGEE_TEST_CHECK(probe.sizes[1] > probe.sizes[2]);
                            IMGEE_TEST_CHECK(probe.sizes[2] > probe.sizes[3]);
                            for (int hi = 0; hi < 4; ++hi) {
                                IMGEE_TEST_CHECK(probe.sizes[hi] >= 16.0f - 0.01f);
                            }
                        };

                        runLegacySizeCheck(atlasFonts.regular16);
                        runLegacySizeCheck(nullptr);

                        ImGui::GetStyle().FontSizeBase = savedStyleBase;
                    }
#endif

                    // 6. Document-scoped regularFont baseline (ambient window font 12px != regularFont 16px):
                    //    Inline links, bold links, heading links (proportional + legacy h1Font), link wrapping,
                    //    and HEADING pre-spacing GetActiveBodyZoomScale must all see regularFont (16px) cleanly.
                    {
                        struct RegScopeProbe {
                            ImFont* normalFont      = nullptr;
                            float   normalSize      = 0.0f;
                            ImFont* linkFont        = nullptr;
                            float   linkSize        = 0.0f;
                            ImFont* headingPreFont  = nullptr;
                            float   headingPreZoom  = 0.0f;
                            int     linkHits        = 0;
                            int     headingHits     = 0;
                        };

                        auto probeDocWithAmbientCompact12 = [&](const char* mdText, ImGui::MarkdownConfig& cfg, RegScopeProbe& outProbe, float* outHeight) {
                            cfg.userData = &outProbe;
                            cfg.formatCallback = [](const ImGui::MarkdownFormatInfo& info, bool start) {
                                if (start && info.config && info.config->userData) {
                                    RegScopeProbe* p = static_cast<RegScopeProbe*>(info.config->userData);
                                    if (info.type == ImGui::MarkdownFormatType::HEADING) {
                                        p->headingPreFont = ImGui::GetFont();
                                        p->headingPreZoom = ImGui::MarkdownDetail::GetActiveBodyZoomScale(info.config->regularFont);
                                        ++p->headingHits;
                                    }
                                }
                                ImGui::defaultMarkdownFormatCallback(info, start);
                                if (start && info.config && info.config->userData) {
                                    RegScopeProbe* p = static_cast<RegScopeProbe*>(info.config->userData);
                                    if (info.type == ImGui::MarkdownFormatType::NORMAL_TEXT) {
                                        p->normalFont = ImGui::GetFont();
                                        p->normalSize = ImGui::GetFontSize();
                                    } else if (info.type == ImGui::MarkdownFormatType::LINK) {
                                        p->linkFont = ImGui::GetFont();
                                        p->linkSize = ImGui::GetFontSize();
                                        ++p->linkHits;
                                    }
                                }
                            };

                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(480.0f, 400.0f), ImGuiCond_Always);
                            ImGui::Begin("V161RegBaselineWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            ImGui::ImGeeCompat::PushFont(atlasFonts.compact12);
                            ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
                            IMGEE_TEST_CHECK(ImGui::GetFont() == atlasFonts.compact12);

                            const float y0 = ImGui::GetCursorPosY();
                            StackSnapshot rbSnap = StackSnapshot::Capture();
                            ImGui::Markdown::Render(mdText, std::strlen(mdText), cfg);
                            rbSnap.VerifyBalanced("V161RegBaselineWin");
                            const float y1 = ImGui::GetCursorPosY();
                            if (outHeight) {
                                *outHeight = y1 - y0;
                            }

                            // Ambient window font must be cleanly restored after Render()
                            IMGEE_TEST_CHECK(ImGui::GetFont() == atlasFonts.compact12);

                            ImGui::PopFont();
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        // 6a. Inline [link](url) renders in regular16 (matching NORMAL_TEXT), not ambient compact12
                        {
                            RegScopeProbe pInline;
                            ImGui::MarkdownConfig cfgInline;
                            cfgInline.regularFont = atlasFonts.regular16;
                            cfgInline.boldFont    = atlasFonts.bold16;
                            probeDocWithAmbientCompact12("Normal text [inline link](https://example.com) tail", cfgInline, pInline, nullptr);
                            IMGEE_TEST_CHECK(pInline.normalFont == atlasFonts.regular16);
                            IMGEE_TEST_CHECK(pInline.linkHits >= 1);
                            IMGEE_TEST_CHECK(pInline.linkFont == atlasFonts.regular16);
                            IMGEE_TEST_CHECK(std::fabs(pInline.linkSize - pInline.normalSize) < 0.1f);
                            IMGEE_TEST_CHECK(std::fabs(pInline.linkSize - 16.0f) < 0.6f);
                        }

                        // 6b. Multi-word link wraps at 16px (matching identical plain text height under same narrow wrapWidth)
                        {
                            RegScopeProbe pWrapPlain, pWrapLink;
                            ImGui::MarkdownConfig cfgWrap;
                            cfgWrap.regularFont = atlasFonts.regular16;
                            cfgWrap.wrapWidth   = 140.0f;
                            float hWrapPlain = 0.0f;
                            float hWrapLink  = 0.0f;
                            probeDocWithAmbientCompact12("Alpha Bravo Charlie Delta Echo Foxtrot Golf", cfgWrap, pWrapPlain, &hWrapPlain);
                            probeDocWithAmbientCompact12("[Alpha Bravo Charlie Delta Echo Foxtrot Golf](https://example.com)", cfgWrap, pWrapLink, &hWrapLink);
                            IMGEE_TEST_CHECK(hWrapPlain > 24.0f);
                            IMGEE_TEST_CHECK(std::fabs(hWrapLink - hWrapPlain) < 2.5f);
                        }

                        // 6c. **[bold link](url)** uses boldFont (not clobbered back to regularFont)
                        {
                            RegScopeProbe pBold;
                            ImGui::MarkdownConfig cfgBold;
                            cfgBold.regularFont = atlasFonts.regular16;
                            cfgBold.boldFont    = atlasFonts.bold16;
                            probeDocWithAmbientCompact12("**[Bold Link](https://example.com)**", cfgBold, pBold, nullptr);
                            IMGEE_TEST_CHECK(pBold.linkHits >= 1);
                            IMGEE_TEST_CHECK(pBold.linkFont == atlasFonts.bold16);
                            IMGEE_TEST_CHECK(std::fabs(pBold.linkSize - 16.0f) < 0.6f);
                        }

                        // 6d. # [Heading Link](url) preserves proportional heading font/size AND reports 1.0f pre-spacing zoom
                        {
                            RegScopeProbe pPropHead;
                            ImGui::MarkdownConfig cfgPropHead;
                            cfgPropHead.regularFont = atlasFonts.regular16;
                            cfgPropHead.boldFont    = atlasFonts.bold16;
                            cfgPropHead.ApplyProportionalHeadings(atlasFonts.bold16, 1.50f, 1.25f, 1.12f, 1.00f);
                            cfgPropHead.headingFormats[0].separator = false;
                            probeDocWithAmbientCompact12("# [Prop Heading Link](https://example.com)", cfgPropHead, pPropHead, nullptr);
                            IMGEE_TEST_CHECK(pPropHead.headingHits == 1);
                            IMGEE_TEST_CHECK(pPropHead.headingPreFont == atlasFonts.regular16);
                            IMGEE_TEST_CHECK(std::fabs(pPropHead.headingPreZoom - 1.0f) < 0.01f);
                            IMGEE_TEST_CHECK(pPropHead.linkHits >= 1);
                            IMGEE_TEST_CHECK(pPropHead.linkFont == atlasFonts.bold16);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                            IMGEE_TEST_CHECK(std::fabs(pPropHead.linkSize - 24.0f) < 0.6f);
#else
                            IMGEE_TEST_CHECK(std::fabs(pPropHead.linkSize - 16.0f) < 0.6f);
#endif
                        }

                        // 6e. # [Heading Link](url) preserves legacy fixed h1Font (wideBold24, 24px, scale == 0.0f)
                        {
                            RegScopeProbe pLegHead;
                            ImGui::MarkdownConfig cfgLegHead;
                            cfgLegHead.regularFont = atlasFonts.regular16;
                            cfgLegHead.boldFont    = atlasFonts.bold16;
                            cfgLegHead.h1Font      = atlasFonts.wideBold24;
                            cfgLegHead.headingFormats[0].separator = false;
                            probeDocWithAmbientCompact12("# [Legacy Heading Link](https://example.com)", cfgLegHead, pLegHead, nullptr);
                            IMGEE_TEST_CHECK(pLegHead.headingHits == 1);
                            IMGEE_TEST_CHECK(pLegHead.headingPreFont == atlasFonts.regular16);
                            IMGEE_TEST_CHECK(std::fabs(pLegHead.headingPreZoom - 1.0f) < 0.01f);
                            IMGEE_TEST_CHECK(pLegHead.linkHits >= 1);
                            IMGEE_TEST_CHECK(pLegHead.linkFont == atlasFonts.wideBold24);
                            IMGEE_TEST_CHECK(std::fabs(pLegHead.linkSize - 24.0f) < 0.6f);
                        }
                    }

                    // ------------------------------------------------------------------------
                    // 7zt. ImGee v1.6.1: Fast Table Pre-Filter, MarkdownExt Preprocess Cache &
                    //      DocumentViewer Section-Chunk Virtualization (~200 KB manual)
                    // ------------------------------------------------------------------------
                    {
                        // 1. Layer 1 & Layer 2 standalone checks:
                        //    - Backtick-leading GFM table row (`fn()` | desc) still parses cleanly under '|' pre-filter
                        //    - PreprocessMarkdownExt + RenderPreprocessedMarkdownExt + repeated MarkdownExt LRU cache hits
                        {
                            const char* btTableMd =
                                "> [!NOTE]\n"
                                "> Callout with **bold** and <kbd>Ctrl+F</kbd>\n\n"
                                "`func_a()` | First function description\n"
                                "---|---\n"
                                "`func_b()` | Second function description\n";
                            ImGui::MarkdownConfig extCfg;
                            extCfg.regularFont = atlasFonts.regular16;
                            extCfg.boldFont    = atlasFonts.bold16;
                            extCfg.monoFont    = atlasFonts.compact12;

                            std::string preOut;
                            const bool wasMod = ImGui::PreprocessMarkdownExt(btTableMd, std::strlen(btTableMd), extCfg, preOut);
                            IMGEE_TEST_CHECK(wasMod);
                            IMGEE_TEST_CHECK(preOut.find("<callout") != std::string::npos);

                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(520.0f, 360.0f), ImGuiCond_Always);
                            ImGui::Begin("V161CacheTableWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            StackSnapshot ctSnap = StackSnapshot::Capture();
                            // Exercise both direct RenderPreprocessedMarkdownExt and repeated MarkdownExt LRU cache hits
                            ImGui::RenderPreprocessedMarkdownExt(preOut.c_str(), preOut.size(), &extCfg, true);
                            ImGui::MarkdownExt(btTableMd, std::strlen(btTableMd), &extCfg, true);
                            ImGui::MarkdownExt(btTableMd, std::strlen(btTableMd), &extCfg, true);
                            ctSnap.VerifyBalanced("V161CacheTableWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }

                        // 2. Layer 3: Large ~200 KB synthetic manual with 30 H2 sections, tables, fenced code blocks,
                        //    callouts, <kbd>, <!-- doc-style: preset=manual h2-space=18 -->, and Ctrl+F search.
                        const int kNumSections = 30;
                        std::string bigManual;
                        bigManual.reserve(220000);
                        bigManual += "<!-- doc-style: preset=manual h2-space=18 -->\n";
                        bigManual += "# Synthetic Large Reference Manual\n\n";
                        bigManual += "Overview paragraph introducing the reference manual.\n\n";
                        for (int sec = 1; sec <= kNumSections; ++sec) {
                            char hdrBuf[128];
                            std::snprintf(hdrBuf, sizeof(hdrBuf), "## Section %02d Reference\n\n", sec);
                            bigManual += hdrBuf;
                            bigManual += "This section documents ZYXEL_VIRTUAL_NEEDLE item one with <kbd>Ctrl+F</kbd> and ";
                            bigManual += "an [inline anchor](#section-01-reference) plus enough prose to fill realistic manual width.\n\n";
                            for (int para = 0; para < 34; ++para) {
                                bigManual += "Detailed technical guidance explaining configuration parameters, frame timing, layout behavior, "
                                             "coordinate conventions, and best practices for cockpit UI components across zoom levels. ";
                            }
                            bigManual += "\n\n";
                            bigManual += "> [!NOTE]\n";
                            bigManual += "> Callout block inside section with nested text.\n";
                            if (sec == 2) {
                                // Fake heading inside callout must NEVER split the callout block
                                bigManual += "> ## Not A Split Heading Inside Callout\n";
                            }
                            bigManual += "\n";
                            bigManual += "| Parameter | Type | Default | Description |\n";
                            bigManual += "| :--- | :--- | ---: | :--- |\n";
                            bigManual += "| `alpha` | float | 1.0 | Primary control value |\n";
                            bigManual += "| `beta` | int | 42 | Secondary tuning index |\n\n";
                            bigManual += "```lua\n";
                            bigManual += "-- Fenced code block sample\n";
                            if (sec == 3) {
                                bigManual += "## Not A Split Heading Inside Fence\n";
                            }
                            bigManual += "local x = compute_value(1.5, 2.5)\n";
                            bigManual += "```\n\n";
                            bigManual += "Closing summary referencing ZYXEL_VIRTUAL_NEEDLE item two for section verification.\n\n";
                        }
                        IMGEE_TEST_CHECK(bigManual.size() >= 180000u);

                        struct VirtDocProbe {
                            int   h2Count            = 0;
                            int   h2StartOfDocTrue   = 0;
                            float lastH2SpaceBefore  = -1.0f;
                        };
                        VirtDocProbe vProbe;

                        ImGui::MarkdownConfig vMdCfg;
                        vMdCfg.regularFont = atlasFonts.regular16;
                        vMdCfg.boldFont    = atlasFonts.bold16;
                        vMdCfg.monoFont    = atlasFonts.compact12;
                        vMdCfg.userData    = &vProbe;
                        vMdCfg.formatCallback = [](const ImGui::MarkdownFormatInfo& info, bool start) {
                            if (start && info.type == ImGui::MarkdownFormatType::HEADING &&
                                info.level == 2 && ImGui::MarkdownDetail::GetRenderNestingDepth() == 1 &&
                                info.config && info.config->userData) {
                                VirtDocProbe* p = static_cast<VirtDocProbe*>(info.config->userData);
                                ++p->h2Count;
                                if (info.isStartOfDoc) ++p->h2StartOfDocTrue;
                                p->lastH2SpaceBefore = info.config->headingFormats[1].spaceBefore;
                            }
                            ImGui::defaultMarkdownFormatCallback(info, start);
                        };

                        ImGui::DocumentViewerConfig vCfg;
                        vCfg.markdownConfig     = &vMdCfg;
                        vCfg.showHeaderRow1     = false;
                        vCfg.showHeaderRow2     = false;
                        vCfg.showFooter         = false;
                        vCfg.maxTocHeadingLevel = 2;

                        ImGui::DocumentViewerState vState;
                        vState.search_open = true;
                        std::snprintf(vState.search_query, sizeof(vState.search_query), "%s", "ZYXEL_VIRTUAL_NEEDLE");
                        vState.search_active_index = 25;

                        auto runVirtFrame = [&](float winW, float winH, float* outScrollMaxY) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_Always);
                            ImGui::Begin("V161VirtDocWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot vSnap = StackSnapshot::Capture();
                            ImGui::DocumentViewer("##virt_doc_test", bigManual.c_str(), bigManual.size(), vState, &vCfg, ImVec2(0.0f, 0.0f));
                            vSnap.VerifyBalanced("V161VirtDocWin");
                            if (outScrollMaxY) {
                                ImGuiWindow* bodyWin = nullptr;
                                if (ImGuiContext* gctx = ImGui::GetCurrentContext()) {
                                    for (int wi = 0; wi < gctx->Windows.Size; ++wi) {
                                        ImGuiWindow* w = gctx->Windows[wi];
                                        if (w && w->Name && std::strstr(w->Name, "V161VirtDocWin") != nullptr &&
                                            std::strstr(w->Name, "##dv_markdown_body") != nullptr) {
                                            bodyWin = w;
                                            break;
                                        }
                                    }
                                }
                                *outScrollMaxY = bodyWin ? bodyWin->ScrollMax.y : -1.0f;
                            }
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        // Frame 1: Full measure pass
                        float scrollMaxF1 = 0.0f;
                        runVirtFrame(720.0f, 520.0f, &scrollMaxF1);
                        IMGEE_TEST_CHECK(vState._chunks.size() == static_cast<size_t>(kNumSections + 1)); // 1 intro + 30 H2s (callout/fence ## ignored)
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks == vState._chunks.size());
                        IMGEE_TEST_CHECK(vState.toc.size() == static_cast<size_t>(kNumSections + 1)); // 1 H1 + 30 H2
                        IMGEE_TEST_CHECK(vState.search_match_count == kNumSections * 2);
                        IMGEE_TEST_CHECK(vState.search_match_ys.size() == static_cast<size_t>(kNumSections * 2));
                        IMGEE_TEST_CHECK(vProbe.h2Count == kNumSections);
                        IMGEE_TEST_CHECK(vProbe.h2StartOfDocTrue == 0);
                        IMGEE_TEST_CHECK(std::fabs(vProbe.lastH2SpaceBefore - 18.0f) < 0.01f);

                        std::vector<float> baselineTocYs;
                        baselineTocYs.reserve(vState.toc.size());
                        for (size_t ti = 0; ti < vState.toc.size(); ++ti) {
                            IMGEE_TEST_CHECK(vState.toc[ti].content_y >= 0.0f);
                            if (ti > 0) {
                                IMGEE_TEST_CHECK(vState.toc[ti].content_y > vState.toc[ti - 1].content_y);
                            }
                            baselineTocYs.push_back(vState.toc[ti].content_y);
                        }

                        // Frame 2: Steady-state at top (ScrollMaxY reflects Frame 1's full measure)
                        float scrollMaxTop = 0.0f;
                        runVirtFrame(720.0f, 520.0f, &scrollMaxTop);
                        IMGEE_TEST_CHECK(scrollMaxTop > 2000.0f);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks > 0u);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks < vState._chunks.size() / 3u);
                        IMGEE_TEST_CHECK(vState.search_match_count == kNumSections * 2);
                        IMGEE_TEST_CHECK(vState.search_match_ys.size() == static_cast<size_t>(kNumSections * 2));

                        // Frame 3: Steady-state at top again (ScrollMaxY now reflects Frame 2's culled Dummies!)
                        float scrollMaxTopCulled = 0.0f;
                        runVirtFrame(720.0f, 520.0f, &scrollMaxTopCulled);
                        IMGEE_TEST_CHECK(std::fabs(scrollMaxTopCulled - scrollMaxTop) < 1.0f);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks < vState._chunks.size() / 3u);

                        // Scroll to middle (Section 15): verify culling, ScrollMaxY parity, doc-style on k > 0, and TOC stability
                        vState.pending_raw_scroll_y = baselineTocYs[15];
                        runVirtFrame(720.0f, 520.0f, nullptr); // applies ScrollTarget
                        vProbe.h2Count = 0;
                        vProbe.h2StartOfDocTrue = 0;
                        vProbe.lastH2SpaceBefore = -1.0f;
                        float scrollMaxMid = 0.0f;
                        runVirtFrame(720.0f, 520.0f, &scrollMaxMid); // renders middle band
                        float scrollMaxMid2 = 0.0f;
                        runVirtFrame(720.0f, 520.0f, &scrollMaxMid2);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks > 0u);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks < vState._chunks.size() / 3u);
                        IMGEE_TEST_CHECK(std::fabs(scrollMaxMid2 - scrollMaxTop) < 1.0f);
                        IMGEE_TEST_CHECK(vProbe.h2Count >= 1);
                        IMGEE_TEST_CHECK(vProbe.h2StartOfDocTrue == 0);
                        IMGEE_TEST_CHECK(std::fabs(vProbe.lastH2SpaceBefore - 18.0f) < 0.01f);
                        IMGEE_TEST_CHECK(vState.search_match_count == kNumSections * 2);
                        for (size_t ti = 0; ti < vState.toc.size(); ++ti) {
                            IMGEE_TEST_CHECK(std::fabs(vState.toc[ti].content_y - baselineTocYs[ti]) < 1.0f);
                        }

                        // Scroll to bottom: verify culling & exact ScrollMaxY parity when last chunk renders
                        vState.pending_raw_scroll_y = scrollMaxTop;
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        float scrollMaxBot = 0.0f;
                        runVirtFrame(720.0f, 520.0f, &scrollMaxBot);
                        float scrollMaxBot2 = 0.0f;
                        runVirtFrame(720.0f, 520.0f, &scrollMaxBot2);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks > 0u);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks < vState._chunks.size() / 3u);
                        IMGEE_TEST_CHECK(std::fabs(scrollMaxBot2 - scrollMaxTop) < 1.0f);
                        IMGEE_TEST_CHECK(vState.search_match_count == kNumSections * 2);

                        // Resize viewport narrower (720 -> 460): triggers full re-measure, increases ScrollMaxY, then resumes culling
                        vState.pending_raw_scroll_y = 0.0f;
                        runVirtFrame(460.0f, 520.0f, nullptr);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks == vState._chunks.size());
                        float scrollMaxNarrow = 0.0f;
                        runVirtFrame(460.0f, 520.0f, &scrollMaxNarrow);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks < vState._chunks.size() / 3u);
                        IMGEE_TEST_CHECK(scrollMaxNarrow > scrollMaxTop + 50.0f);

                        // Change zoom (1.0 -> 1.5): triggers full re-measure, then resumes culling on next frame
                        vState.viewport.SetZoom(1.50f);
                        runVirtFrame(460.0f, 520.0f, nullptr);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks == vState._chunks.size());
                        float scrollMaxZoomed = 0.0f;
                        runVirtFrame(460.0f, 520.0f, &scrollMaxZoomed);
                        IMGEE_TEST_CHECK(vState._last_frame_rendered_chunks < vState._chunks.size() / 3u);
                        IMGEE_TEST_CHECK(scrollMaxZoomed > scrollMaxNarrow + 50.0f);

                        // v1.7.0 Zoom- & Resize-Invariant Scroll Anchoring (DocumentViewer)
                        auto readVirtScroll = [&](float& outScrollY, float& outScrollMaxY) {
                            outScrollY    = -1.0f;
                            outScrollMaxY = -1.0f;
                            if (ImGuiContext* gctx = ImGui::GetCurrentContext()) {
                                for (int wi = 0; wi < gctx->Windows.Size; ++wi) {
                                    ImGuiWindow* w = gctx->Windows[wi];
                                    if (w && w->Name && std::strstr(w->Name, "V161VirtDocWin") != nullptr &&
                                        std::strstr(w->Name, "##dv_markdown_body") != nullptr) {
                                        outScrollY    = w->Scroll.y;
                                        outScrollMaxY = w->ScrollMax.y;
                                        break;
                                    }
                                }
                            }
                        };

                        // Return to 1.0x @ 720px and scroll deep into Section 20 (+24px past heading top)
                        vState.viewport.SetZoom(1.00f);
                        vState.pending_raw_scroll_y = 0.0f;
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        const float sec20TargetY = (std::max)(0.0f, vState.toc[20].content_y - 14.0f + 24.0f);
                        vState.pending_raw_scroll_y = sec20TargetY;
                        runVirtFrame(720.0f, 520.0f, nullptr); // schedules SetScrollY
                        runVirtFrame(720.0f, 520.0f, nullptr); // settles Scroll.y == sec20TargetY
                        float origScrollY = 0.0f, origScrollMax = 0.0f;
                        readVirtScroll(origScrollY, origScrollMax);
                        IMGEE_TEST_CHECK(std::fabs(origScrollY - sec20TargetY) < 1.5f);
                        IMGEE_TEST_CHECK(vState.active_toc_index == 20);

                        // Zoom 1.0x -> 1.5x -> 1.75x: active_toc_index stays locked to Section 20 on every frame (zero 1-frame flicker!)
                        vState.viewport.SetZoom(1.50f);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        IMGEE_TEST_CHECK(vState.active_toc_index == 20);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        IMGEE_TEST_CHECK(vState.active_toc_index == 20);

                        vState.viewport.SetZoom(1.75f);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        IMGEE_TEST_CHECK(vState.active_toc_index == 20);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        IMGEE_TEST_CHECK(vState.active_toc_index == 20);

                        // Simulate 325ms debounced width resize (720 -> 500) while latched: stays on Section 20!
                        runVirtFrame(500.0f, 520.0f, nullptr);
                        IMGEE_TEST_CHECK(vState.active_toc_index == 20);
                        runVirtFrame(500.0f, 520.0f, nullptr);
                        IMGEE_TEST_CHECK(vState.active_toc_index == 20);

                        // Return to 720px and 1.0x: final Scroll.y returns within < 2px of original reading spot (zero drift!)
                        vState.viewport.SetZoom(1.00f);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        IMGEE_TEST_CHECK(vState.active_toc_index == 20);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        float roundTripY = 0.0f, roundTripMax = 0.0f;
                        readVirtScroll(roundTripY, roundTripMax);
                        IMGEE_TEST_CHECK(vState.active_toc_index == 20);
                        IMGEE_TEST_CHECK(std::fabs(roundTripY - origScrollY) < 2.0f);

                        // Top-pin + saved_scroll_y bonus anchoring: Jump to Top -> Zoom 1.0x -> 1.5x -> stays at 0, Return lands on Section 20!
                        IMGEE_TEST_CHECK(ImGui::ToggleDocumentScrollReset(vState));
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        float topY = 0.0f, topMax = 0.0f;
                        readVirtScroll(topY, topMax);
                        IMGEE_TEST_CHECK(topY <= 1.0f);

                        vState.viewport.SetZoom(1.50f);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        readVirtScroll(topY, topMax);
                        IMGEE_TEST_CHECK(topY <= 1.0f); // Top pin preserved across zoom!

                        IMGEE_TEST_CHECK(ImGui::ToggleDocumentScrollReset(vState)); // Return to Reading Spot at 1.5x!
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        IMGEE_TEST_CHECK(vState.active_toc_index == 20);

                        // Bottom-pin check: scroll to ScrollMaxY -> zoom 1.5x -> 1.0x -> 1.4x stays pinned at bottom
                        float preBotY = 0.0f, preBotMax = 0.0f;
                        readVirtScroll(preBotY, preBotMax);
                        vState.pending_raw_scroll_y = preBotMax;
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        vState.viewport.SetZoom(1.00f);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        float botY1 = 0.0f, botMax1 = 0.0f;
                        readVirtScroll(botY1, botMax1);
                        IMGEE_TEST_CHECK(botMax1 > 500.0f);
                        IMGEE_TEST_CHECK(std::fabs(botY1 - botMax1) <= 4.0f);
                        IMGEE_TEST_CHECK(vState.active_toc_index == static_cast<int>(vState.toc.size()) - 1);

                        vState.viewport.SetZoom(1.40f);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        runVirtFrame(720.0f, 520.0f, nullptr);
                        float botY2 = 0.0f, botMax2 = 0.0f;
                        readVirtScroll(botY2, botMax2);
                        IMGEE_TEST_CHECK(botMax2 > botMax1 + 100.0f);
                        IMGEE_TEST_CHECK(std::fabs(botY2 - botMax2) <= 4.0f);

                        // Standalone BeginZoomedViewport proportional scroll preservation (50% mid + 100% bottom tail-follow + 0% top pin)
                        {
                            ImGui::ZoomableViewportState zvState;
                            IMGEE_TEST_CHECK(zvState.preserve_scroll_on_zoom == true);
                            float zvScrollY = 0.0f;
                            float zvScrollMaxY = 0.0f;
                            float zvPendingSetY = -1.0f;

                            auto runStandaloneZoomVp = [&](float winW) {
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(winW, 240.0f), ImGuiCond_Always);
                                ImGui::Begin("V170ZoomVpScrollWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                                if (ImGui::BeginZoomedViewport("##standalone_zv_body", zvState, ImVec2(0.0f, 0.0f), ImGuiWindowFlags_AlwaysVerticalScrollbar)) {
                                    if (zvPendingSetY >= 0.0f) {
                                        ImGui::SetScrollY(zvPendingSetY);
                                        zvPendingSetY = -1.0f;
                                    }
                                    for (int li = 0; li < 70; ++li) {
                                        ImGui::Text("Console log line %02d: telemetry sample alpha beta gamma", li);
                                    }
                                    zvScrollY    = ImGui::GetScrollY();
                                    zvScrollMaxY = ImGui::GetScrollMaxY();
                                }
                                ImGui::EndZoomedViewport(zvState);
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };

                            // Settle 1.0x layout and scroll to 50%
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            IMGEE_TEST_CHECK(zvScrollMaxY > 400.0f);
                            const float zvMidOrigY = zvScrollMaxY * 0.50f;
                            zvPendingSetY = zvMidOrigY;
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            IMGEE_TEST_CHECK(std::fabs(zvScrollY - zvMidOrigY) < 2.0f);

                            // Zoom 1.0x -> 1.6x: stays right at ~50% of new larger ScrollMaxY
                            zvState.SetZoom(1.60f);
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            const float fracZoomed = zvScrollY / (std::max)(1.0f, zvScrollMaxY);
                            IMGEE_TEST_CHECK(std::fabs(fracZoomed - 0.50f) < 0.03f);

                            // Zoom back 1.6x -> 1.0x: returns within < 2px of original 50% spot
                            zvState.SetZoom(1.00f);
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            IMGEE_TEST_CHECK(std::fabs(zvScrollY - zvMidOrigY) < 2.0f);

                            // Bottom tail-follow: scroll to ScrollMaxY -> zoom 1.0x -> 1.5x stays pinned to bottom
                            zvPendingSetY = zvScrollMaxY;
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            zvState.SetZoom(1.50f);
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            IMGEE_TEST_CHECK(std::fabs(zvScrollY - zvScrollMaxY) <= 4.0f);

                            // Top-pin: scroll to 0 -> zoom 1.5x -> 0.8x stays at 0
                            zvPendingSetY = 0.0f;
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            zvState.SetZoom(0.80f);
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            runStandaloneZoomVp(480.0f);
                            IMGEE_TEST_CHECK(zvScrollY <= 1.0f);
                        }
                    }

                    // ------------------------------------------------------------------------
                    // 7zu. ImGee v1.7.0 (RFC Rev 3.1 Phase 1B): Standalone WindowChrome Suite
                    //      Level-1 Panel, Level-2 [Gear] Configurator Popover, Binary
                    //      AdaptiveCollapse (16px hysteresis), Split Glass/Saturation IDs,
                    //      !supports_transparency Preservation, Light/Dark Backdrop Polarity,
                    //      VR Chrome Invariant & Wheel-Gesture Ownership Lock
                    // ------------------------------------------------------------------------
                    {
                        IMGEE_TEST_CHECK(IMGEE_VERSION_NUM >= 10700);
                        IMGEE_TEST_CHECK(std::string(IMGEE_VERSION).size() >= 5);

                        // 1. Level-1 Panel, CalcChromeMinWidth, [Fit] visibility gate, VR invariant, 1.0x font isolation & debounced zoom
                        {
                            ImGui::WindowChromeConfig pCfg;
                            pCfg.title                 = "Panel Telemetry";
                            pCfg.tier                  = ImGui::WindowChromeTier::Panel;
                            pCfg.width_policy          = ImGui::WindowChromeWidthPolicy::MinWidthLock;
                            pCfg.zoom_commit_delay_sec = 0.0f; // Exercises host.debounce_zoom_resize -> 0.325s fallback

                            ImGui::WindowChromeHost hDesktop;
                            hDesktop.is_self_decorated = true;
                            hDesktop.is_popped_out     = false;
                            hDesktop.is_in_vr          = false;
                            hDesktop.is_resizable      = true;
                            hDesktop.scale_on_zoom     = true;

                            ImGui::WindowChromeHost hFixedAspect = hDesktop;
                            hFixedAspect.is_resizable = false;

                            ImGui::WindowChromeHost hReflowDoc = hDesktop;
                            hReflowDoc.scale_on_zoom = false;

                            ImGui::WindowChromeHost hVr = hDesktop;
                            hVr.is_in_vr = true;

                            ImGui::WindowChromeState pState;
                            ImGui::WindowChromeActions actDesktop;
                            ImGui::WindowChromeActions actVr;
                            float minWDesktop = 0.0f;
                            float minWFixed   = 0.0f;
                            float minWReflow  = 0.0f;
                            float bodyFontBefore = 0.0f;
                            float bodyFontAfter  = 0.0f;

                            // Frame A: Desktop Level-1 Panel with zoomed body font (verify 1.0x chrome doesn't leak)
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(920.0f, 360.0f), ImGuiCond_Always);
                            ImGui::Begin("V170ChromePanelWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            minWDesktop = ImGui::CalcChromeMinWidth(pCfg, &hDesktop);
                            minWFixed   = ImGui::CalcChromeMinWidth(pCfg, &hFixedAspect);
                            minWReflow  = ImGui::CalcChromeMinWidth(pCfg, &hReflowDoc);

                            ImGui::ImGeeCompat::SetWindowFontScale(1.50f);
                            bodyFontBefore = ImGui::GetFontSize();
                            StackSnapshot cpSnap = StackSnapshot::Capture();
                            actDesktop = ImGui::DrawWindowChromeBar(pCfg, hDesktop, pState);
                            cpSnap.VerifyBalanced("V170ChromePanelWin");
                            bodyFontAfter = ImGui::GetFontSize();
                            ImGui::ImGeeCompat::SetWindowFontScale(1.0f);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();

                            IMGEE_TEST_CHECK(minWDesktop > 220.0f);
                            IMGEE_TEST_CHECK(minWDesktop > minWFixed + 8.0f);  // [Fit] hidden when !is_resizable
                            IMGEE_TEST_CHECK(minWDesktop > minWReflow + 8.0f); // [Fit] hidden when !scale_on_zoom
                            IMGEE_TEST_CHECK(!actDesktop.is_collapsed);
                            IMGEE_TEST_CHECK(actDesktop.drag_rect_max.x > actDesktop.drag_rect_min.x + 20.0f);
                            IMGEE_TEST_CHECK(actDesktop.drag_rect_max.y > actDesktop.drag_rect_min.y + 8.0f);
                            IMGEE_TEST_CHECK(actDesktop.measured_chrome_h > 32.0f);
                            IMGEE_TEST_CHECK(std::fabs(bodyFontAfter - bodyFontBefore) < 0.1f);

                            // Frame B: VR Chrome Invariant (Row 1 still renders, drag_rect cleared, Pop-Out hidden)
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(920.0f, 360.0f), ImGuiCond_Always);
                            ImGui::Begin("V170ChromePanelWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            StackSnapshot vrSnap = StackSnapshot::Capture();
                            actVr = ImGui::DrawWindowChromeBar(pCfg, hVr, pState);
                            vrSnap.VerifyBalanced("V170ChromePanelWin_VR");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();

                            IMGEE_TEST_CHECK(actVr.measured_chrome_h > 32.0f);
                            IMGEE_TEST_CHECK(std::fabs(actVr.drag_rect_max.x - actVr.drag_rect_min.x) < 0.01f);

                            // Debounced zoom commit test (0.325s host fallback): edit via RecordZoomEdit, hold < 0.325s, commit >= 0.325s
                            ImGui::WindowChromeHost hDeb = hDesktop;
                            hDeb.debounce_zoom_resize = true;
                            IMGEE_TEST_CHECK(std::fabs(ImGui::WindowChromeDetail::ResolveEffectiveCommitDelay(pCfg, hDeb) - 0.325f) < 0.001f);
                            pState.SetZoom(1.00f);
                            pState.viewport.SetZoom(1.25f);
                            ImGui::WindowChromeDetail::RecordZoomEdit(pState, false);

                            io.DeltaTime = 0.20f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(920.0f, 360.0f), ImGuiCond_Always);
                            ImGui::Begin("V170ChromePanelWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            ImGui::WindowChromeActions actWait = ImGui::DrawWindowChromeBar(pCfg, hDeb, pState);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                            IMGEE_TEST_CHECK(!actWait.zoom_committed);

                            io.DeltaTime = 0.20f; // total 0.40s >= 0.325s
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(920.0f, 360.0f), ImGuiCond_Always);
                            ImGui::Begin("V170ChromePanelWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            ImGui::WindowChromeActions actCommit = ImGui::DrawWindowChromeBar(pCfg, hDeb, pState);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                            IMGEE_TEST_CHECK(actCommit.zoom_committed);
                            IMGEE_TEST_CHECK(std::fabs(actCommit.from_zoom - 1.00f) < 0.001f);
                            IMGEE_TEST_CHECK(std::fabs(actCommit.to_zoom   - 1.25f) < 0.001f);

                            // Instant (0ms) 1-click Reset / Restore Zoom commit even when host.debounce_zoom_resize == true
                            ImGui::WindowChromeConfig rstCfg = pCfg;
                            rstCfg.enable_row1          = false;
                            rstCfg.enable_fit           = false;
                            rstCfg.enable_theme         = false;
                            rstCfg.enable_glass         = false;
                            rstCfg.enable_opacity       = false;
                            rstCfg.enable_cursor_toggle = false;
                            ImVec2 wcRstCenter(0.0f, 0.0f);
                            auto runWcRstFrame = [&](ImVec2 mpos, bool lmb, bool captureRect) -> ImGui::WindowChromeActions {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                                io.AddMousePosEvent(mpos.x, mpos.y);
                                io.AddMouseButtonEvent(0, lmb);
#else
                                io.MousePos = mpos;
                                io.MouseDown[0] = lmb;
#endif
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(520.0f, 160.0f), ImGuiCond_Always);
                                ImGui::Begin("V170ChromeRstWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                ImGui::WindowChromeActions act;
                                ImGui::DrawWindowChromeZoomSuite(rstCfg, hDeb, pState, act, false);
                                if (captureRect) {
                                    const ImVec2 rMin = ImGui::GetItemRectMin();
                                    const ImVec2 rMax = ImGui::GetItemRectMax();
                                    wcRstCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                                }
                                ImGui::WindowChromeDetail::FlushZoomCommit(rstCfg, hDeb, pState, act);
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                                return act;
                            };
                            (void)runWcRstFrame(ImVec2(5.0f, 5.0f), false, true);
                            (void)runWcRstFrame(wcRstCenter, false, false);
                            (void)runWcRstFrame(wcRstCenter, true,  false);
                            ImGui::WindowChromeActions actWcRst = runWcRstFrame(wcRstCenter, false, false);
                            IMGEE_TEST_CHECK(actWcRst.zoom_changed);
                            IMGEE_TEST_CHECK(actWcRst.zoom_committed); // 0ms immediate commit!
                            IMGEE_TEST_CHECK(std::fabs(actWcRst.from_zoom - 1.25f) < 0.001f);
                            IMGEE_TEST_CHECK(std::fabs(actWcRst.to_zoom   - 1.00f) < 0.001f);
                            (void)runWcRstFrame(ImVec2(0.0f, 0.0f), false, false);
                        }

                        // 2. Level-2 Widget / [Gear] Configurator Popover hygiene (never opens while moving,
                        //    VR focus gate, auto-close on !is_in_front && !is_in_vr, auto-close on is_moving,
                        //    and zoom_slider_dragging reset every frame)
                        {
                            ImGui::WindowChromeConfig wCfg;
                            wCfg.title = "Compact Mixer";
                            wCfg.tier  = ImGui::WindowChromeTier::Widget;

                            ImGui::WindowChromeHost wHost;
                            wHost.is_self_decorated = true;
                            wHost.is_resizable      = false;
                            wHost.is_in_front       = true;
                            wHost.is_in_vr          = false;
                            wHost.is_moving         = false;

                            ImGui::WindowChromeState wState;
                            auto runWidgetFrame = [&](const ImGui::WindowChromeHost& h) -> ImGui::WindowChromeActions {
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(328.0f, 252.0f), ImGuiCond_Always);
                                ImGui::Begin("V170ChromeWidgetWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                StackSnapshot wSnap = StackSnapshot::Capture();
                                ImGui::WindowChromeActions act = ImGui::DrawWindowChromeBar(wCfg, h, wState);
                                wSnap.VerifyBalanced("V170ChromeWidgetWin");
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                                return act;
                            };

                            // Cannot open while host.is_moving == true
                            wHost.is_moving = true;
                            wState.configurator_open = true;
                            ImGui::WindowChromeActions wActMove = runWidgetFrame(wHost);
                            IMGEE_TEST_CHECK(wActMove.is_collapsed);
                            IMGEE_TEST_CHECK(!wState.configurator_open);

                            // Open cleanly when stationary and in front
                            wHost.is_moving = false;
                            wState.configurator_open = true;
                            (void)runWidgetFrame(wHost);
                            IMGEE_TEST_CHECK(wState.configurator_open);
                            IMGEE_TEST_CHECK(wState._popup_is_open_imgui);

                            // VR focus gate: (!is_in_front && is_in_vr) MUST keep popover open!
                            wHost.is_in_front = false;
                            wHost.is_in_vr    = true;
                            (void)runWidgetFrame(wHost);
                            IMGEE_TEST_CHECK(wState.configurator_open);
                            IMGEE_TEST_CHECK(wState._popup_is_open_imgui);

                            // Desktop focus loss: (!is_in_front && !is_in_vr) MUST auto-close immediately!
                            wHost.is_in_vr = false;
                            (void)runWidgetFrame(wHost);
                            IMGEE_TEST_CHECK(!wState.configurator_open);
                            IMGEE_TEST_CHECK(!wState._popup_is_open_imgui);

                            // Re-open, simulate stranded zoom_slider_dragging = true, then trigger host.is_moving
                            wHost.is_in_front = true;
                            wState.configurator_open = true;
                            (void)runWidgetFrame(wHost);
                            IMGEE_TEST_CHECK(wState.configurator_open);

                            wState.zoom_slider_dragging = true;
                            wHost.is_moving = true;
                            (void)runWidgetFrame(wHost);
                            IMGEE_TEST_CHECK(!wState.configurator_open);
                            IMGEE_TEST_CHECK(!wState.zoom_slider_dragging);
                        }

                        // 3. Binary AdaptiveCollapse with 16px deadband hysteresis
                        {
                            ImGui::WindowChromeConfig aCfg;
                            aCfg.title                  = "Adaptive Panel";
                            aCfg.tier                   = ImGui::WindowChromeTier::Panel;
                            aCfg.width_policy           = ImGui::WindowChromeWidthPolicy::AdaptiveCollapse;
                            aCfg.collapse_hysteresis_px = 16.0f;

                            ImGui::WindowChromeHost aHost;
                            ImGui::WindowChromeState aState;

                            float measuredMinW = 0.0f;
                            auto runAdaptiveFrame = [&](float winW) -> ImGui::WindowChromeActions {
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(winW, 280.0f), ImGuiCond_Always);
                                ImGui::Begin("V170AdaptiveWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                                measuredMinW = ImGui::CalcChromeMinWidth(aCfg, &aHost);
                                StackSnapshot aSnap = StackSnapshot::Capture();
                                ImGui::WindowChromeActions act = ImGui::DrawWindowChromeBar(aCfg, aHost, aState);
                                aSnap.VerifyBalanced("V170AdaptiveWin");
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                                return act;
                            };

                            const float padX2 = ImGui::GetStyle().WindowPadding.x * 2.0f;
                            // Probe min width at generous window width -> expanded
                            ImGui::WindowChromeActions a0 = runAdaptiveFrame(1000.0f);
                            IMGEE_TEST_CHECK(!a0.is_collapsed);
                            IMGEE_TEST_CHECK(measuredMinW > 200.0f);

                            // Shrink below min_w (avail_w = min_w - 6) -> collapses
                            ImGui::WindowChromeActions a1 = runAdaptiveFrame(measuredMinW + padX2 - 6.0f);
                            IMGEE_TEST_CHECK(a1.is_collapsed);

                            // Widen into deadband (avail_w = min_w + 8 < min_w + 16) -> MUST stay collapsed!
                            ImGui::WindowChromeActions a2 = runAdaptiveFrame(measuredMinW + padX2 + 8.0f);
                            IMGEE_TEST_CHECK(a2.is_collapsed);

                            // Widen past hysteresis threshold (avail_w = min_w + 20 >= min_w + 16) -> re-expands!
                            ImGui::WindowChromeActions a3 = runAdaptiveFrame(measuredMinW + padX2 + 20.0f);
                            IMGEE_TEST_CHECK(!a3.is_collapsed);

                            // Narrow back into [min_w + 4] (>= min_w) -> MUST stay expanded!
                            ImGui::WindowChromeActions a4 = runAdaptiveFrame(measuredMinW + padX2 + 4.0f);
                            IMGEE_TEST_CHECK(!a4.is_collapsed);
                        }

                        // 4. Split glass_opacity / opaque_saturation ID isolation & !supports_transparency preservation
                        {
                            ImGui::WindowChromeConfig sCfg;
                            sCfg.title = "Split Mode Panel";
                            sCfg.tier  = ImGui::WindowChromeTier::Panel;

                            ImGui::WindowChromeHost sHost;
                            sHost.supports_transparency = true;

                            ImGui::WindowChromeState sState;
                            sState.glass_on          = true;
                            sState.glass_opacity     = 0.65f;
                            sState.opaque_saturation = 0.40f;

                            // In-sim Glass active
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(960.0f, 260.0f), ImGuiCond_Always);
                            ImGui::Begin("V170SplitWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            IMGEE_TEST_CHECK(sState.IsEffectiveGlass(sHost));
                            ImGui::WindowChromeActions sAct1 = ImGui::DrawWindowChromeBar(sCfg, sHost, sState);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                            IMGEE_TEST_CHECK(!sAct1.glass_changed);
                            IMGEE_TEST_CHECK(std::fabs(sState.glass_opacity - 0.65f) < 0.001f);
                            IMGEE_TEST_CHECK(std::fabs(sState.opaque_saturation - 0.40f) < 0.001f);

                            // Pop-out (!supports_transparency): effective_glass == false, state.glass_on preserved == true
                            sHost.supports_transparency = false;
                            sHost.is_popped_out         = true;
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(960.0f, 260.0f), ImGuiCond_Always);
                            ImGui::Begin("V170SplitWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            IMGEE_TEST_CHECK(!sState.IsEffectiveGlass(sHost));
                            ImGui::WindowChromeActions sAct2 = ImGui::DrawWindowChromeBar(sCfg, sHost, sState);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                            IMGEE_TEST_CHECK(sState.glass_on == true);
                            IMGEE_TEST_CHECK(!sAct2.glass_changed);
                            IMGEE_TEST_CHECK(std::fabs(sState.glass_opacity - 0.65f) < 0.001f);
                            IMGEE_TEST_CHECK(std::fabs(sState.opaque_saturation - 0.40f) < 0.001f);
                        }

                        // 5. DrawWindowChromeBackdrop light / dark luminance polarity
                        {
                            ImGui::WindowChromeHost bHost;
                            ImGui::WindowChromeState bState;

                            // Dark theme -> dark neutral opaque backdrop (alpha == 1.0, lum < 0.25)
                            ImGui::ApplyWindowChromeTheme(ImGui::WindowChromeTheme_Charcoal);
                            const ImVec4 darkCol = ImGui::GetWindowChromeBackdropColor();
                            const float darkLum = 0.2126f * darkCol.x + 0.7152f * darkCol.y + 0.0722f * darkCol.z;
                            IMGEE_TEST_CHECK(std::fabs(darkCol.w - 1.0f) < 0.001f);
                            IMGEE_TEST_CHECK(darkLum < 0.25f);

                            // Light theme -> light neutral opaque backdrop (alpha == 1.0, lum > 0.85)
                            ImGui::ApplyWindowChromeTheme(ImGui::WindowChromeTheme_Light);
                            const ImVec4 lightCol = ImGui::GetWindowChromeBackdropColor();
                            const float lightLum = 0.2126f * lightCol.x + 0.7152f * lightCol.y + 0.0722f * lightCol.z;
                            IMGEE_TEST_CHECK(std::fabs(lightCol.w - 1.0f) < 0.001f);
                            IMGEE_TEST_CHECK(lightLum > 0.85f);

                            // Verify DrawWindowChromeBackdrop emits 0 rects when glass is active,
                            // 1 neutral rect at saturation == 0%, and 2 rects (neutral + WindowBg tint) at saturation > 0%
                            int vtxGlassDelta      = 0;
                            int vtxOpaqueZeroDelta = 0;
                            int vtxOpaqueSatDelta  = 0;
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(300.0f, 200.0f), ImGuiCond_Always);
                            ImGui::Begin("V170BackdropWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            ImDrawList* bdl = ImGui::GetWindowDrawList();
                            bHost.supports_transparency = true;
                            bState.glass_on = true;
                            const int v0 = bdl->VtxBuffer.Size;
                            ImGui::DrawWindowChromeBackdrop(bHost, bState);
                            vtxGlassDelta = bdl->VtxBuffer.Size - v0;

                            bState.glass_on = false;
                            bState.opaque_saturation = 0.0f;
                            const int v1 = bdl->VtxBuffer.Size;
                            ImGui::DrawWindowChromeBackdrop(bHost, bState);
                            vtxOpaqueZeroDelta = bdl->VtxBuffer.Size - v1;

                            bState.opaque_saturation = 0.60f;
                            const int v2 = bdl->VtxBuffer.Size;
                            ImGui::DrawWindowChromeBackdrop(bHost, bState);
                            vtxOpaqueSatDelta = bdl->VtxBuffer.Size - v2;
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();

                            IMGEE_TEST_CHECK(vtxGlassDelta == 0);
                            IMGEE_TEST_CHECK(vtxOpaqueZeroDelta > 0);
                            IMGEE_TEST_CHECK(vtxOpaqueSatDelta == vtxOpaqueZeroDelta * 2);

                            // Restore default Charcoal theme for subsequent checks
                            ImGui::ApplyDefaultTheme();
                        }

                        // 6. Wheel-gesture ownership lock between Zoom slider and Theme combo in WindowChrome
                        {
                            ImGui::ClearWheelGestureLock();
                            ImGui::WindowChromeConfig wlCfg;
                            wlCfg.enable_row1          = false;
                            wlCfg.enable_glass         = false;
                            wlCfg.enable_opacity       = false;
                            wlCfg.enable_cursor_toggle = false;
                            wlCfg.enable_fit           = false;

                            ImGui::WindowChromeHost wlHost;
                            ImGui::WindowChromeState wlState;
                            wlState.theme_index = 0;

                            ImVec2 zoomCenter(0.0f, 0.0f);
                            ImVec2 themeCenter(0.0f, 0.0f);

                            auto runWheelChromeFrame = [&](float dt, ImVec2 mpos, float wheel, bool probeRects) -> ImGui::WindowChromeActions {
                                io.DeltaTime  = dt;
                                io.MousePos   = mpos;
                                io.MouseWheel = wheel;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(640.0f, 160.0f), ImGuiCond_Always);
                                ImGui::Begin("V170WheelLockWin", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                                ImGui::WindowChromeActions act;
                                ImGui::DrawWindowChromeZoomSuite(wlCfg, wlHost, wlState, act, false);
                                if (probeRects) {
                                    // Locate zoom slider horizontally between [-] and [+] using window coords
                                    const ImVec2 zEnd = ImGui::GetItemRectMax();
                                    const ImVec2 zMin = ImGui::GetItemRectMin();
                                    const float fh = ImGui::GetFrameHeight();
                                    const float isp = ImGui::GetStyle().ItemInnerSpacing.x;
                                    // [Reset] is last item; [+] is 1 button left; slider is left of [+]
                                    zoomCenter = ImVec2(zMin.x - (fh + isp) * 1.5f - 10.0f, (zMin.y + zEnd.y) * 0.5f);
                                }
                                ImGui::SameLine(0.0f, ImGui::GetStyle().ItemSpacing.x * 2.0f);
                                ImGui::DrawWindowChromeThemePicker(wlCfg, wlState, act, 0.0f);
                                if (probeRects) {
                                    const ImVec2 tMin = ImGui::GetItemRectMin();
                                    const ImVec2 tMax = ImGui::GetItemRectMax();
                                    themeCenter = ImVec2((tMin.x + tMax.x) * 0.5f, (tMin.y + tMax.y) * 0.5f);
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                                io.MouseWheel = 0.0f;
                                return act;
                            };

                            // Probe widget centers
                            (void)runWheelChromeFrame(1.0f / 60.0f, ImVec2(5.0f, 5.0f), 0.0f, true);
                            // Start wheel gesture on Zoom slider
                            (void)runWheelChromeFrame(1.0f / 60.0f, zoomCenter, 1.0f, false);
                            IMGEE_TEST_CHECK(wlState.GetZoom() > 1.001f);

                            // Immediately drift onto Theme combo (< 0.45s) while continuing to wheel -> Theme MUST NOT mutate!
                            ImGui::WindowChromeActions actBlocked = runWheelChromeFrame(0.10f, themeCenter, -1.0f, false);
                            IMGEE_TEST_CHECK(!actBlocked.theme_changed);
                            IMGEE_TEST_CHECK(wlState.theme_index == 0);

                            // Pause >= 0.45s with no wheel ticks, then scroll Theme combo -> Theme mutates cleanly!
                            (void)runWheelChromeFrame(0.50f, themeCenter, 0.0f, false);
                            ImGui::WindowChromeActions actAllowed = runWheelChromeFrame(1.0f / 60.0f, themeCenter, -1.0f, false);
                            IMGEE_TEST_CHECK(actAllowed.theme_changed);
                            IMGEE_TEST_CHECK(wlState.theme_index == 1);

                            ImGui::ClearWheelGestureLock();
                            io.MousePos = ImVec2(0.0f, 0.0f);
                        }

                        // 7. Row-2 right-justification, non-overlap at exact min_w, popped-out [Pop-In] width & extra_left_w
                        {
                            ImGui::WindowChromeConfig r2Cfg;
                            r2Cfg.tier           = ImGui::WindowChromeTier::Panel;
                            r2Cfg.title          = "Right-Justified Panel";
                            r2Cfg.show_separator = false; // So GetItemRectMax() right after DrawWindowChromeBar() is the rightmost Row-2 control

                            ImGui::WindowChromeHost hInSim;
                            hInSim.is_self_decorated     = true;
                            hInSim.is_popped_out         = false;
                            hInSim.supports_transparency = true;
                            hInSim.is_in_vr              = false;

                            ImGui::WindowChromeHost hPopout = hInSim;
                            hPopout.is_popped_out         = true;
                            hPopout.supports_transparency = false;
                            hPopout.is_self_decorated     = false;

                            ImGui::WindowChromeHost hPopoutVr = hPopout;
                            hPopoutVr.is_in_vr = true;

                            ImGui::WindowChromeState r2St;
                            r2St.glass_on = true;

                            float minWInSim    = 0.0f;
                            float minWPopout   = 0.0f;
                            float minWPopoutVr = 0.0f;
                            float minWExtra    = 0.0f;
                            float outerWInSim  = 0.0f;
                            float padX2        = 0.0f;

                            // 7a. Wide panel (1040px): right group lands flush at content right edge (in-sim Glass ON)
                            float wideInSimRightEdge = 0.0f;
                            float wideInSimContentR  = 0.0f;
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(1040.0f, 200.0f), ImGuiCond_Always);
                            ImGui::Begin("V170R2WideInSim", nullptr,
                                         ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            padX2        = ImGui::GetStyle().WindowPadding.x * 2.0f;
                            minWInSim    = ImGui::CalcChromeMinWidth(r2Cfg, &hInSim);
                            minWPopout   = ImGui::CalcChromeMinWidth(r2Cfg, &hPopout);
                            minWPopoutVr = ImGui::CalcChromeMinWidth(r2Cfg, &hPopoutVr);
                            minWExtra    = ImGui::CalcChromeMinWidth(r2Cfg, &hInSim, 96.0f);
                            outerWInSim  = ImGui::CalcChromeOuterMinWidth(r2Cfg, &hInSim);
                            wideInSimContentR = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x - ImGui::GetStyle().WindowPadding.x;
                            (void)ImGui::DrawWindowChromeBar(r2Cfg, hInSim, r2St);
                            wideInSimRightEdge = ImGui::GetItemRectMax().x;
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();

                            IMGEE_TEST_CHECK(minWPopout > minWInSim + 5.0f);
                            IMGEE_TEST_CHECK(minWPopoutVr < minWPopout - 5.0f);
                            IMGEE_TEST_CHECK(std::fabs(minWExtra - (minWInSim + 96.0f)) <= 1.0f);
                            IMGEE_TEST_CHECK(std::fabs(outerWInSim - std::ceil(minWInSim + padX2)) <= 0.5f);
                            IMGEE_TEST_CHECK(std::fabs(wideInSimRightEdge - wideInSimContentR) <= 2.5f);

                            // 7b. Wide popped-out panel (1040px, Saturation label + [Pop-In]): [Pop-In] lands flush at right edge
                            float widePopRightEdge = 0.0f;
                            float widePopContentR  = 0.0f;
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(1040.0f, 200.0f), ImGuiCond_Always);
                            ImGui::Begin("V170R2WidePop", nullptr,
                                         ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            widePopContentR = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x - ImGui::GetStyle().WindowPadding.x;
                            (void)ImGui::DrawWindowChromeBar(r2Cfg, hPopout, r2St);
                            widePopRightEdge = ImGui::GetItemRectMax().x;
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                            IMGEE_TEST_CHECK(std::fabs(widePopRightEdge - widePopContentR) <= 2.5f);

                            // 7c. Exact min_w panel (outerW = CalcChromeOuterMinWidth): zero overlap & fits inside right edge
                            float exactRightEdge = 0.0f;
                            float exactContentR  = 0.0f;
                            r2St.glass_on = false; // Use widest ("Saturation") label
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(outerWInSim, 200.0f), ImGuiCond_Always);
                            ImGui::Begin("V170R2ExactMin", nullptr,
                                         ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            exactContentR = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x - ImGui::GetStyle().WindowPadding.x;
                            (void)ImGui::DrawWindowChromeBar(r2Cfg, hInSim, r2St);
                            exactRightEdge = ImGui::GetItemRectMax().x;
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                            IMGEE_TEST_CHECK(exactRightEdge <= exactContentR + 2.5f);
                            IMGEE_TEST_CHECK(exactRightEdge >= exactContentR - 4.0f);
                        }

                        // 8. Row-1 centered title default (center_title = true) + tight-width clamping
                        {
                            ImGui::WindowChromeConfig tCfg;
                            tCfg.title                = "My Window";
                            tCfg.enable_popout_button = false; // So GetItemRectMin/Max right after DrawWindowChromeRow1 is the title

                            ImGui::WindowChromeHost tHost;
                            tHost.is_self_decorated = true;
                            tHost.is_popped_out     = false;
                            tHost.top_right_inset   = 24.0f; // Symmetric right reserve mirroring [Pop-Out]

                            ImGui::WindowChromeState tSt;
                            IMGEE_TEST_CHECK(tCfg.center_title == true);

                            // 8a. Wide window (640px) with center_title = true -> centered across window
                            ImVec2 centeredMin(0.0f, 0.0f), centeredMax(0.0f, 0.0f);
                            ImGui::WindowChromeActions actCen;
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(640.0f, 120.0f), ImGuiCond_Always);
                            ImGui::Begin("V170CenterTitleWin", nullptr,
                                         ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            ImGui::DrawWindowChromeRow1(tCfg, tHost, tSt, actCen, false);
                            centeredMin = ImGui::GetItemRectMin();
                            centeredMax = ImGui::GetItemRectMax();
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();

                            const float winCenterX   = 20.0f + 640.0f * 0.5f;
                            const float titleCenterX = (centeredMin.x + centeredMax.x) * 0.5f;
                            IMGEE_TEST_CHECK(std::fabs(titleCenterX - winCenterX) <= 2.5f);
                            IMGEE_TEST_CHECK(centeredMin.x >= 20.0f + actCen.drag_rect_min.x - 1.0f);
                            IMGEE_TEST_CHECK(centeredMax.x <= 20.0f + actCen.drag_rect_max.x + 1.0f);

                            // 8b. Opt-out center_title = false -> left-aligned right after [X]
                            tCfg.center_title = false;
                            ImVec2 leftMin(0.0f, 0.0f);
                            ImGui::WindowChromeActions actLeft;
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(640.0f, 120.0f), ImGuiCond_Always);
                            ImGui::Begin("V170CenterTitleWin", nullptr,
                                         ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            ImGui::DrawWindowChromeRow1(tCfg, tHost, tSt, actLeft, false);
                            leftMin = ImGui::GetItemRectMin();
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                            IMGEE_TEST_CHECK(leftMin.x < centeredMin.x - 100.0f);

                            // 8c. Tight Widget ([X] + [Gear] + long title at 220px) -> safely clamped inside drag strip
                            tCfg.center_title = true;
                            tCfg.title        = "Very Long Window Title Clamp Check";
                            ImVec2 tightMin(0.0f, 0.0f), tightMax(0.0f, 0.0f);
                            ImGui::WindowChromeActions actTight;
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(220.0f, 120.0f), ImGuiCond_Always);
                            ImGui::Begin("V170TightTitleWin", nullptr,
                                         ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            ImGui::DrawWindowChromeRow1(tCfg, tHost, tSt, actTight, true);
                            tightMin = ImGui::GetItemRectMin();
                            tightMax = ImGui::GetItemRectMax();
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                            IMGEE_TEST_CHECK(tightMin.x >= 20.0f + actTight.drag_rect_min.x - 1.0f);
                            IMGEE_TEST_CHECK(tightMax.x <= 20.0f + actTight.drag_rect_max.x + 1.0f);
                        }

                        // 9. Narrow Widget [Gear] Configurator popover anchor left-shifts toward host_pos.x + pad_x
                        //    to avoid clipping [Fit] on < 300px widgets, while wide widgets stay flush under [Gear]
                        {
                            ImGui::WindowChromeConfig pCfg;
                            pCfg.tier  = ImGui::WindowChromeTier::Widget;
                            pCfg.title = "Narrow";
                            ImGui::WindowChromeHost pHost;
                            pHost.is_in_front = true;
                            pHost.is_moving   = false;
                            ImGui::WindowChromeState pSt;
                            pSt.configurator_open = true;

                            auto runPopupAnchorProbe = [&](const char* winName, float winW,
                                                           float& outGearMinX, float& outPopupX, float& outPopupW) {
                                outGearMinX = 0.0f;
                                outPopupX   = 0.0f;
                                outPopupW   = 0.0f;
                                for (int f = 0; f < 2; ++f) {
                                    io.DeltaTime = 1.0f / 60.0f;
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(winW, 240.0f), ImGuiCond_Always);
                                    ImGui::Begin(winName, nullptr,
                                                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                                    ImGui::WindowChromeActions act;
                                    ImGui::DrawWindowChromeRow1(pCfg, pHost, pSt, act, true);
                                    outGearMinX = pSt._gear_btn_min.x;
                                    ImGui::DrawWindowChromeConfiguratorPopup(pCfg, pHost, pSt, act);
                                    if (ImGui::BeginPopup("##wc_configurator_popup")) {
                                        outPopupX = ImGui::GetWindowPos().x;
                                        outPopupW = ImGui::GetWindowSize().x;
                                        ImGui::EndPopup();
                                    }
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                            };

                            // 9a. Narrow 260px widget: popup slides left of _gear_btn_min.x toward host_pos.x + pad_x
                            float narrowGearX = 0.0f, narrowPopX = 0.0f, narrowPopW = 0.0f;
                            runPopupAnchorProbe("V170NarrowPopoverWin", 260.0f, narrowGearX, narrowPopX, narrowPopW);
                            IMGEE_TEST_CHECK(narrowGearX > 20.0f + ImGui::GetStyle().WindowPadding.x + 10.0f);
                            IMGEE_TEST_CHECK(narrowPopX < narrowGearX - 5.0f);
                            IMGEE_TEST_CHECK(narrowPopX >= 20.0f + ImGui::GetStyle().WindowPadding.x - 0.5f);
                            IMGEE_TEST_CHECK(narrowPopW >= 230.0f);

                            // 9b. Wide 420px widget: popup stays flush under _gear_btn_min.x
                            ImGui::WindowChromeState pStWide;
                            pStWide.configurator_open = true;
                            pSt = pStWide;
                            float wideGearX = 0.0f, widePopX = 0.0f, widePopW = 0.0f;
                            runPopupAnchorProbe("V170WidePopoverWin", 420.0f, wideGearX, widePopX, widePopW);
                            IMGEE_TEST_CHECK(std::fabs(widePopX - wideGearX) <= 1.0f);
                            IMGEE_TEST_CHECK(widePopW >= 235.0f);
                        }
                    }

                    // 7zv. Passive Part-1 OverlayCanvas (extensions/Overlay/imgui_overlay_canvas.h):
                    //      1) Double-buffered immediate lifecycle (pre-commit isolation, swap, empty commit, clear),
                    //      2) Off-frame MeasureOverlayBubble() outside NewFrame() (tiers, body splitting, notch, null-ctx fallback)
                    //         and exact pixel parity with rendered geometry,
                    //      3) BottomLeft vs TopLeft coordinate mapping & clamp_to_canvas bounds,
                    //      4) Retained / TTL expiration, RemoveRetained(), ID upsert, IsEmpty() -> 0 draw vertices,
                    //      5) StyledText inline spans, OverlayTextItem, OverlayBadgeItem & light-theme polarity.
                    {
                        const ImGuiWindowFlags kOverlayFlags =
                            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                            ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings |
                            ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus;

                        // 1. Double-buffered immediate frame lifecycle
                        ImGui::OverlayCanvas canvas;
                        IMGEE_TEST_CHECK(canvas.IsEmpty());

                        ImGui::OverlayBubbleItem bSample;
                        bSample.x      = 40.0f;
                        bSample.y      = 60.0f;
                        bSample.origin = ImGui::OverlayCoordOrigin::BottomLeft;
                        bSample.tier   = ImGui::OverlayBubbleTier::Compact;
                        bSample.title  = "Flight Status";
                        bSample.lines  = { "IAS 142 kt | ALT 5,500 ft", "HDG 270 | VS +0 fpm" };

                        canvas.BeginImmediateFrame();
                        canvas.AddBubble(bSample);
                        // Pre-commit: staging has item, committed is still empty -> IsEmpty() stays true
                        IMGEE_TEST_CHECK(canvas.IsEmpty());

                        canvas.CommitImmediateFrame();
                        IMGEE_TEST_CHECK(!canvas.IsEmpty());

                        // Starting next frame clears staging only; committed snapshot remains live until next commit
                        canvas.BeginImmediateFrame();
                        IMGEE_TEST_CHECK(!canvas.IsEmpty());

                        // Empty commit clears committed buffer
                        canvas.CommitImmediateFrame();
                        IMGEE_TEST_CHECK(canvas.IsEmpty());

                        // ClearImmediate empties both staging and committed
                        canvas.BeginImmediateFrame();
                        canvas.AddBubble(bSample);
                        canvas.CommitImmediateFrame();
                        IMGEE_TEST_CHECK(!canvas.IsEmpty());
                        canvas.ClearImmediate();
                        IMGEE_TEST_CHECK(canvas.IsEmpty());

                        // 2. Synchronous off-frame MeasureOverlayBubble() (OUTSIDE ImGui::NewFrame()!)
                        //    CurrentWindow == nullptr right here; MeasureOverlayBubble must use direct ImFont::CalcTextSizeA()
                        ImGui::OverlayBubbleItem bCompact  = bSample;
                        ImGui::OverlayBubbleItem bStandard = bSample;
                        ImGui::OverlayBubbleItem bLarge    = bSample;
                        bCompact.tier  = ImGui::OverlayBubbleTier::Compact;
                        bStandard.tier = ImGui::OverlayBubbleTier::Standard;
                        bLarge.tier    = ImGui::OverlayBubbleTier::Large;

                        const ImGui::OverlayBubbleMetrics mCompact  = ImGui::MeasureOverlayBubble(bCompact);
                        const ImGui::OverlayBubbleMetrics mStandard = ImGui::MeasureOverlayBubble(bStandard);
                        const ImGui::OverlayBubbleMetrics mLarge    = ImGui::MeasureOverlayBubble(bLarge);

                        IMGEE_TEST_CHECK(mCompact.width > 40.0f && mCompact.height > 20.0f);
                        IMGEE_TEST_CHECK(mCompact.notch_height > 0.0f);
                        IMGEE_TEST_CHECK(std::fabs(mCompact.total_height - (mCompact.height + mCompact.notch_height)) < 0.01f);
                        IMGEE_TEST_CHECK(mCompact.width < mStandard.width && mStandard.width < mLarge.width);
                        IMGEE_TEST_CHECK(mCompact.height < mStandard.height && mStandard.height < mLarge.height);
                        IMGEE_TEST_CHECK(mCompact.notch_height < mStandard.notch_height && mStandard.notch_height < mLarge.notch_height);
                        IMGEE_TEST_CHECK(mCompact.total_height < mStandard.total_height && mStandard.total_height < mLarge.total_height);

                        // show_pointer_notch = false -> notch_height == 0 and total_height == height
                        ImGui::OverlayBubbleItem bNoNotch = bStandard;
                        bNoNotch.show_pointer_notch = false;
                        const ImGui::OverlayBubbleMetrics mNoNotch = ImGui::MeasureOverlayBubble(bNoNotch);
                        IMGEE_TEST_CHECK(mNoNotch.notch_height == 0.0f);
                        IMGEE_TEST_CHECK(std::fabs(mNoNotch.total_height - mNoNotch.height) < 0.01f);
                        IMGEE_TEST_CHECK(std::fabs(mNoNotch.height - mStandard.height) < 0.01f);

                        // body newline splitting matches explicit lines vector exactly
                        ImGui::OverlayBubbleItem bBodySplit;
                        bBodySplit.tier  = ImGui::OverlayBubbleTier::Standard;
                        bBodySplit.title = bStandard.title;
                        bBodySplit.body  = "IAS 142 kt | ALT 5,500 ft\nHDG 270 | VS +0 fpm";
                        const ImGui::OverlayBubbleMetrics mBodySplit = ImGui::MeasureOverlayBubble(bBodySplit);
                        IMGEE_TEST_CHECK(std::fabs(mBodySplit.width - mStandard.width) < 0.01f);
                        IMGEE_TEST_CHECK(std::fabs(mBodySplit.total_height - mStandard.total_height) < 0.01f);

                        // Analytic fallback when GImGui == nullptr (no crash, valid positive metrics)
                        ImGui::SetCurrentContext(nullptr);
                        const ImGui::OverlayBubbleMetrics mNullCtx = ImGui::MeasureOverlayBubble(bStandard);
                        ImGui::SetCurrentContext(ctx);
                        IMGEE_TEST_CHECK(mNullCtx.width > 40.0f && mNullCtx.height > 20.0f);
                        IMGEE_TEST_CHECK(mNullCtx.total_height > mNullCtx.height);

                        // 3. BottomLeft vs TopLeft placement & parity with MeasureOverlayBubble()
                        auto measureRenderedVtxBounds = [&](ImGui::OverlayCanvas& c, const ImVec2& canvasSz,
                                                            double tSec, int& outVtxAdded,
                                                            ImVec2& outMin, ImVec2& outMax) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(canvasSz, ImGuiCond_Always);
                            ImGui::Begin("##V170OverlayCanvasTest", nullptr, kOverlayFlags);
                            ImDrawList* dl = ImGui::GetWindowDrawList();
                            const int before = dl->VtxBuffer.Size;
                            c.Render(canvasSz, tSec);
                            const int after = dl->VtxBuffer.Size;
                            outVtxAdded = after - before;
                            outMin = ImVec2( 1e9f,  1e9f);
                            outMax = ImVec2(-1e9f, -1e9f);
                            for (int vi = before; vi < after; ++vi) {
                                const ImVec2 p = dl->VtxBuffer[vi].pos;
                                if (p.x < outMin.x) outMin.x = p.x;
                                if (p.y < outMin.y) outMin.y = p.y;
                                if (p.x > outMax.x) outMax.x = p.x;
                                if (p.y > outMax.y) outMax.y = p.y;
                            }
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        const ImVec2 kCanvasSz(800.0f, 600.0f);
                        int vtxAdded = 0;
                        ImVec2 vMin(0, 0), vMax(0, 0);

                        // 3a. BottomLeft at (40, 60): sits above y_screen = 600 - 60 = 540
                        canvas.BeginImmediateFrame();
                        canvas.AddBubble(bStandard);
                        canvas.CommitImmediateFrame();
                        measureRenderedVtxBounds(canvas, kCanvasSz, 10.0, vtxAdded, vMin, vMax);
                        IMGEE_TEST_CHECK(vtxAdded > 0);
                        // Account for 1px horizontal / +3px drop-shadow expansion
                        IMGEE_TEST_CHECK(std::fabs(vMin.x - (40.0f - 1.0f)) <= 2.5f);
                        IMGEE_TEST_CHECK(std::fabs(vMax.x - (40.0f + mStandard.width + 1.0f)) <= 2.5f);
                        IMGEE_TEST_CHECK(std::fabs(vMin.y - (600.0f - 60.0f - mStandard.total_height)) <= 3.0f);
                        IMGEE_TEST_CHECK(std::fabs(vMax.y - (600.0f - 60.0f + 2.0f)) <= 3.0f);

                        // 3b. TopLeft at (40, 60): card top starts at y = 60, notch tip at 60 + total_height
                        ImGui::OverlayBubbleItem bTopLeft = bStandard;
                        bTopLeft.origin = ImGui::OverlayCoordOrigin::TopLeft;
                        canvas.BeginImmediateFrame();
                        canvas.AddBubble(bTopLeft);
                        canvas.CommitImmediateFrame();
                        measureRenderedVtxBounds(canvas, kCanvasSz, 10.0, vtxAdded, vMin, vMax);
                        IMGEE_TEST_CHECK(vtxAdded > 0);
                        IMGEE_TEST_CHECK(std::fabs(vMin.y - 60.0f) <= 3.0f);
                        IMGEE_TEST_CHECK(std::fabs(vMax.y - (60.0f + mStandard.total_height + 2.0f)) <= 3.0f);

                        // 3c. clamp_to_canvas keeps out-of-bounds BottomLeft & TopLeft bubbles strictly inside canvas
                        ImGui::OverlayBubbleItem bOffNeg = bStandard;
                        bOffNeg.x = -120.0f;
                        bOffNeg.y = -40.0f;
                        bOffNeg.clamp_to_canvas = true;
                        ImGui::OverlayBubbleItem bOffPos = bStandard;
                        bOffPos.x = 1200.0f;
                        bOffPos.y = 900.0f;
                        bOffPos.clamp_to_canvas = true;
                        canvas.BeginImmediateFrame();
                        canvas.AddBubble(bOffNeg);
                        canvas.AddBubble(bOffPos);
                        canvas.CommitImmediateFrame();
                        measureRenderedVtxBounds(canvas, kCanvasSz, 10.0, vtxAdded, vMin, vMax);
                        IMGEE_TEST_CHECK(vtxAdded > 0);
                        IMGEE_TEST_CHECK(vMin.x >= 0.0f && vMax.x <= kCanvasSz.x);
                        IMGEE_TEST_CHECK(vMin.y >= 0.0f && vMax.y <= kCanvasSz.y);

                        canvas.ClearImmediate();
                        IMGEE_TEST_CHECK(canvas.IsEmpty(10.0));

                        // 4. Retained / TTL API, RemoveRetained, ID upsert & 0-draw-call idle guarantee
                        ImGui::OverlayBubbleItem bRet = bCompact;
                        bRet.ttl_sec      = 2.0f;
                        bRet.accent_color = ImVec4(0.25f, 0.78f, 0.95f, 1.0f);
                        bRet.use_styled_text = true;
                        bRet.title = "<b>Overlay</b> <color=green>ACTIVE</color>";
                        bRet.lines = { "Press <kbd>F1</kbd> or <badge>HUD</badge> <dim>v1.7</dim>" };

                        ImGui::OverlayTextItem tRet;
                        tRet.x           = 12.0f;
                        tRet.y           = 24.0f;
                        tRet.origin      = ImGui::OverlayCoordOrigin::BottomLeft;
                        tRet.text        = "FPS 120\nVR Ready";
                        tRet.drop_shadow = true;
                        tRet.pill_bg     = true;
                        tRet.ttl_sec     = 0.0f; // persistent

                        ImGui::OverlayBadgeItem gRet;
                        gRet.x          = 400.0f;
                        gRet.y          = 18.0f;
                        gRet.origin     = ImGui::OverlayCoordOrigin::TopLeft;
                        gRet.anchor_x   = 0.5f;
                        gRet.anchor_y   = 0.0f;
                        gRet.text       = "SPLIT VIEW";
                        gRet.dot_color  = ImVec4(0.30f, 0.90f, 0.45f, 1.0f);
                        gRet.ttl_sec    = 5.0f;

                        canvas.PostBubble("b1", bRet, 100.0);
                        canvas.PostText("t1", tRet, 100.0);
                        canvas.PostBadge("g1", gRet, 100.0);
                        IMGEE_TEST_CHECK(!canvas.IsEmpty(101.0));

                        // Render live retained items under both dark and light themes
                        measureRenderedVtxBounds(canvas, kCanvasSz, 101.0, vtxAdded, vMin, vMax);
                        IMGEE_TEST_CHECK(vtxAdded > 0);
                        ImGui::StyleColorsLight();
                        measureRenderedVtxBounds(canvas, kCanvasSz, 101.5, vtxAdded, vMin, vMax);
                        IMGEE_TEST_CHECK(vtxAdded > 0);
                        ImGui::StyleColorsDark();

                        // Remove persistent text item
                        IMGEE_TEST_CHECK(canvas.RemoveRetained("t1") == true);
                        IMGEE_TEST_CHECK(canvas.RemoveRetained("t1") == false);

                        // At t = 102.5: b1 (ttl 2s) expired, g1 (ttl 5s) still live
                        IMGEE_TEST_CHECK(!canvas.IsEmpty(102.5));
                        canvas.PruneExpired(102.5);
                        IMGEE_TEST_CHECK(!canvas.IsEmpty(102.5));

                        // At t = 106.0: g1 expired -> IsEmpty() true and Render() emits 0 vertices!
                        IMGEE_TEST_CHECK(canvas.IsEmpty(106.0));
                        measureRenderedVtxBounds(canvas, kCanvasSz, 106.0, vtxAdded, vMin, vMax);
                        IMGEE_TEST_CHECK(vtxAdded == 0);

                        // ID replacement across item kinds
                        canvas.PostBubble("slot_a", bCompact, 200.0);
                        canvas.PostBadge("slot_a", gRet, 200.0);
                        IMGEE_TEST_CHECK(!canvas.IsEmpty(201.0));
                        IMGEE_TEST_CHECK(canvas.RemoveRetained("slot_a") == true);
                        IMGEE_TEST_CHECK(canvas.IsEmpty(201.0));

                        // 5. Per-canvas SetTopClampMargin / GetTopClampMargin (menu-bar clearance)
                        IMGEE_TEST_CHECK(std::fabs(canvas.GetTopClampMargin() - 6.0f) < 0.01f);
                        canvas.SetTopClampMargin(34.0f);
                        IMGEE_TEST_CHECK(std::fabs(canvas.GetTopClampMargin() - 34.0f) < 0.01f);

                        // Top-clamped Bubble, Text, and Badge each clamp to y == 34.0f (outer AA stroke fringe >= 32.0f)
                        ImGui::OverlayBubbleItem bTopClamp = bCompact;
                        bTopClamp.origin = ImGui::OverlayCoordOrigin::TopLeft;
                        bTopClamp.x = 20.0f;
                        bTopClamp.y = -10.0f;
                        bTopClamp.clamp_to_canvas = true;
                        canvas.BeginImmediateFrame();
                        canvas.AddBubble(bTopClamp);
                        canvas.CommitImmediateFrame();
                        measureRenderedVtxBounds(canvas, kCanvasSz, 205.0, vtxAdded, vMin, vMax);
                        IMGEE_TEST_CHECK(vtxAdded > 0);
                        IMGEE_TEST_CHECK(vMin.y >= 32.0f && vMin.y <= 34.5f);

                        ImGui::OverlayTextItem tTopClamp;
                        tTopClamp.origin = ImGui::OverlayCoordOrigin::TopLeft;
                        tTopClamp.x = 220.0f;
                        tTopClamp.y = 0.0f;
                        tTopClamp.text = "TOP LABEL";
                        tTopClamp.pill_bg = true;
                        tTopClamp.clamp_to_canvas = true;
                        canvas.BeginImmediateFrame();
                        canvas.AddText(tTopClamp);
                        canvas.CommitImmediateFrame();
                        measureRenderedVtxBounds(canvas, kCanvasSz, 205.0, vtxAdded, vMin, vMax);
                        IMGEE_TEST_CHECK(vtxAdded > 0);
                        IMGEE_TEST_CHECK(vMin.y >= 32.0f && vMin.y <= 34.5f);

                        ImGui::OverlayBadgeItem gTopClamp;
                        gTopClamp.origin = ImGui::OverlayCoordOrigin::TopLeft;
                        gTopClamp.x = 420.0f;
                        gTopClamp.y = 2.0f;
                        gTopClamp.text = "TOP BADGE";
                        gTopClamp.clamp_to_canvas = true;
                        canvas.BeginImmediateFrame();
                        canvas.AddBadge(gTopClamp);
                        canvas.CommitImmediateFrame();
                        measureRenderedVtxBounds(canvas, kCanvasSz, 205.0, vtxAdded, vMin, vMax);
                        IMGEE_TEST_CHECK(vtxAdded > 0);
                        IMGEE_TEST_CHECK(vMin.y >= 32.0f && vMin.y <= 34.5f);

                        // Left/right/bottom clamp edges remain at 6.0f while top margin is 34.0f
                        ImGui::OverlayBubbleItem bBotLeftClamp = bCompact;
                        bBotLeftClamp.origin = ImGui::OverlayCoordOrigin::BottomLeft;
                        bBotLeftClamp.x = -50.0f;
                        bBotLeftClamp.y = -20.0f;
                        bBotLeftClamp.clamp_to_canvas = true;
                        canvas.BeginImmediateFrame();
                        canvas.AddBubble(bBotLeftClamp);
                        canvas.CommitImmediateFrame();
                        measureRenderedVtxBounds(canvas, kCanvasSz, 205.0, vtxAdded, vMin, vMax);
                        IMGEE_TEST_CHECK(vtxAdded > 0);
                        IMGEE_TEST_CHECK(std::fabs(vMin.x - (6.0f - 1.0f)) <= 2.5f);
                        IMGEE_TEST_CHECK(std::fabs(vMax.y - (kCanvasSz.y - 6.0f + 2.0f)) <= 3.0f);

                        // Resetting with <= 0 restores default 6.0f
                        canvas.SetTopClampMargin(0.0f);
                        IMGEE_TEST_CHECK(std::fabs(canvas.GetTopClampMargin() - 6.0f) < 0.01f);
                        canvas.SetTopClampMargin(-12.0f);
                        IMGEE_TEST_CHECK(std::fabs(canvas.GetTopClampMargin() - 6.0f) < 0.01f);
                        canvas.ClearImmediate();
                    }

                    // 7zw. File Dialog Enhancements (widgets/imgui_file_dialog.h):
                    //      1) confirm_label on all 4 overloads ("Run", long custom width, nullptr/empty/"##" fallback),
                    //      2) Go-to-Path resolution (~ expansion, relative .., mixed Windows slashes & G:/ drive roots),
                    //      3) TryApplyGotoPath (existing dir, existing file, SaveFileDialog new file in existing parent,
                    //         invalid path error keeps Go-to-Path open),
                    //      4) '/' shortcut (without stray '/' typed into input) & Escape closing Go-to-Path first
                    //         without closing the modal on both OpenFileDialog and SaveFileDialog.
                    {
                        // 1. ResolveConfirmButton & fallback semantics
                        {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::Begin("##V170FileDialogBtnProbe");
                            std::string lbl;
                            float btnW = 0.0f;
                            ImGui::Detail::ResolveConfirmButton("Run", "Open", "##imgee_fd_open", lbl, btnW);
                            IMGEE_TEST_CHECK(lbl == "Run##imgee_fd_open");
                            IMGEE_TEST_CHECK(btnW >= 75.0f);

                            std::string longLbl;
                            float longW = 0.0f;
                            ImGui::Detail::ResolveConfirmButton("Execute Selected Script", "Open", "##imgee_fd_open", longLbl, longW);
                            IMGEE_TEST_CHECK(longLbl == "Execute Selected Script##imgee_fd_open");
                            IMGEE_TEST_CHECK(longW > 75.0f);

                            std::string nullLbl, emptyLbl, hiddenLbl;
                            float nullW = 0.0f, emptyW = 0.0f, hiddenW = 0.0f;
                            ImGui::Detail::ResolveConfirmButton(nullptr, "Open", "##imgee_fd_open", nullLbl, nullW);
                            ImGui::Detail::ResolveConfirmButton("", "Save", "##imgee_fd_save", emptyLbl, emptyW);
                            ImGui::Detail::ResolveConfirmButton("##only_id", "Save", "##imgee_fd_save", hiddenLbl, hiddenW);
                            IMGEE_TEST_CHECK(nullLbl == "Open##imgee_fd_open");
                            IMGEE_TEST_CHECK(emptyLbl == "Save##imgee_fd_save");
                            IMGEE_TEST_CHECK(hiddenLbl == "Save##imgee_fd_save");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }

                        // 2. Pure Go-to-Path string normalization & Windows drive-root preservation
                        IMGEE_TEST_CHECK(ImGui::Detail::ResolveGotoPathString("~", "/work", "/Users/pilot") == "/Users/pilot");
                        IMGEE_TEST_CHECK(ImGui::Detail::ResolveGotoPathString("~/Downloads", "/work", "/Users/pilot") == "/Users/pilot/Downloads");
                        IMGEE_TEST_CHECK(ImGui::Detail::ResolveGotoPathString("~\\Docs\\notes.md", "C:/work", "C:\\Users\\Pilot") == "C:/Users/Pilot/Docs/notes.md");
                        IMGEE_TEST_CHECK(ImGui::Detail::ResolveGotoPathString("  ../sibling/./sub/  ", "/a/b/c") == "/a/b/sibling/sub");
                        IMGEE_TEST_CHECK(ImGui::Detail::ResolveGotoPathString("G:\\", "/a/b") == "G:/");
                        IMGEE_TEST_CHECK(ImGui::Detail::ResolveGotoPathString("G:/", "/a/b") == "G:/");
                        IMGEE_TEST_CHECK(ImGui::Detail::ResolveGotoPathString("G:", "/a/b") == "G:/");
                        IMGEE_TEST_CHECK(ImGui::Detail::ResolveGotoPathString("G:\\foo\\bar\\..", "/a/b") == "G:/foo");
                        IMGEE_TEST_CHECK(ImGui::Detail::ResolveGotoPathString("G:/foo/../../..", "/a/b") == "G:/");
                        IMGEE_TEST_CHECK(ImGui::Detail::NormalizePath("G:/") == "G:/");
                        IMGEE_TEST_CHECK(ImGui::Detail::GetParentDirectory("G:/foo") == "G:/");
                        IMGEE_TEST_CHECK(ImGui::Detail::GetParentDirectory("G:/") == "G:/");
                        IMGEE_TEST_CHECK(ImGui::Detail::JoinPath("G:/", "test.lua") == "G:/test.lua");
                        IMGEE_TEST_CHECK(ImGui::Detail::JoinPath("/", "test.lua") == "/test.lua");

                        // 3. Filesystem TryApplyGotoPath outcomes (existing dir, existing file, Save new file, invalid path)
                        {
                            ImGui::Detail::FileDialogState st;
                            st.current_dir = ".";
                            st.goto_path_open = true;

                            // 3a. Existing directory "."
                            std::snprintf(st.goto_path_input, sizeof(st.goto_path_input), ".");
                            IMGEE_TEST_CHECK(ImGui::Detail::TryApplyGotoPath(st, false) == true);
                            IMGEE_TEST_CHECK(st.goto_path_open == false);
                            IMGEE_TEST_CHECK(st.goto_path_error.empty());
                            IMGEE_TEST_CHECK(st.needs_scan == true);

                            // 3b. Existing file (tempPngName created at test startup in CWD)
                            st.goto_path_open = true;
                            st.selected_file.clear();
                            st.filename_input[0] = '\0';
                            std::snprintf(st.goto_path_input, sizeof(st.goto_path_input), "%s", tempPngName.c_str());
                            IMGEE_TEST_CHECK(ImGui::Detail::TryApplyGotoPath(st, false) == true);
                            IMGEE_TEST_CHECK(st.goto_path_open == false);
                            IMGEE_TEST_CHECK(st.selected_file == tempPngName);
                            IMGEE_TEST_CHECK(std::string(st.filename_input) == tempPngName);

                            // 3c. Non-existent file in existing parent: rejected in Open mode, accepted in Save mode
                            st.goto_path_open = true;
                            st.goto_path_error.clear();
                            std::snprintf(st.goto_path_input, sizeof(st.goto_path_input), "imgee_new_nonexistent_save.lua");
                            IMGEE_TEST_CHECK(ImGui::Detail::TryApplyGotoPath(st, false) == false);
                            IMGEE_TEST_CHECK(st.goto_path_open == true);
                            IMGEE_TEST_CHECK(!st.goto_path_error.empty());

                            IMGEE_TEST_CHECK(ImGui::Detail::TryApplyGotoPath(st, true) == true);
                            IMGEE_TEST_CHECK(st.goto_path_open == false);
                            IMGEE_TEST_CHECK(st.goto_path_error.empty());
                            IMGEE_TEST_CHECK(st.selected_file.empty());
                            IMGEE_TEST_CHECK(std::string(st.filename_input) == "imgee_new_nonexistent_save.lua");

                            // 3d. Missing parent directory: rejected in BOTH Open and Save modes
                            st.goto_path_open = true;
                            st.goto_path_error.clear();
                            std::snprintf(st.goto_path_input, sizeof(st.goto_path_input),
                                          "/imgee_nonexistent_parent_dir_99999/missing.lua");
                            IMGEE_TEST_CHECK(ImGui::Detail::TryApplyGotoPath(st, true) == false);
                            IMGEE_TEST_CHECK(st.goto_path_open == true);
                            IMGEE_TEST_CHECK(!st.goto_path_error.empty());
                        }

                        // 4. Live OpenFileDialog & SaveFileDialog: confirm_label overloads, '/' trigger (no stray '/'),
                        //    and Escape exiting Go-to-Path without closing the modal on first press
                        {
                            auto pressEscapeFrame = [&](bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                                io.AddKeyEvent(ImGuiKey_Escape, down);
#else
                                io.KeyMap[ImGuiKey_Escape] = 27;
                                io.KeysDown[27] = down;
#endif
                            };

                            // 4a. OpenFileDialog (std::string* overload with custom confirm_label = "Run")
                            bool openDlg = true;
                            std::string chosenOpen;
                            const char* kOpenTitle = "V170OpenGotoTest";
                            auto stepOpen = [&]() {
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::OpenFileDialog(kOpenTitle, &openDlg, &chosenOpen, ".", ".lua", "Run");
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };
                            stepOpen(); // opens popup
                            stepOpen(); // modal active
                            IMGEE_TEST_CHECK(openDlg == true);
                            IMGEE_TEST_CHECK(ImGui::Detail::GetDialogState(kOpenTitle).goto_path_open == false);

                            // Press '/' via InputQueueCharacters -> opens Go-to-Path on next frame, no stray '/'
                            io.AddInputCharacter('/');
                            stepOpen();
                            IMGEE_TEST_CHECK(ImGui::Detail::GetDialogState(kOpenTitle).goto_path_open == true);
                            IMGEE_TEST_CHECK(std::string(ImGui::Detail::GetDialogState(kOpenTitle).goto_path_input) == ".");

                            // Render next frame while Go-to-Path is open -> input remains "." (no stray '/')
                            stepOpen();
                            IMGEE_TEST_CHECK(ImGui::Detail::GetDialogState(kOpenTitle).goto_path_open == true);
                            IMGEE_TEST_CHECK(std::string(ImGui::Detail::GetDialogState(kOpenTitle).goto_path_input) == ".");

                            // First Escape closes Go-to-Path ONLY; modal stays open!
                            pressEscapeFrame(true);
                            stepOpen();
                            pressEscapeFrame(false);
                            stepOpen();
                            IMGEE_TEST_CHECK(ImGui::Detail::GetDialogState(kOpenTitle).goto_path_open == false);
                            IMGEE_TEST_CHECK(openDlg == true);

                            // Second Escape closes the modal
                            pressEscapeFrame(true);
                            stepOpen();
                            pressEscapeFrame(false);
                            stepOpen();
                            IMGEE_TEST_CHECK(openDlg == false);

                            // 4b. SaveFileDialog (char* overload with custom confirm_label = "Export")
                            bool saveDlg = true;
                            char saveBuf[256] = {0};
                            const char* kSaveTitle = "V170SaveGotoTest";
                            auto stepSave = [&]() {
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SaveFileDialog(kSaveTitle, &saveDlg, saveBuf, sizeof(saveBuf), ".", "out.lua", ".lua", "Export");
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };
                            stepSave();
                            stepSave();
                            IMGEE_TEST_CHECK(saveDlg == true);

                            io.AddInputCharacter('/');
                            stepSave();
                            IMGEE_TEST_CHECK(ImGui::Detail::GetDialogState(kSaveTitle).goto_path_open == true);
                            stepSave();
                            IMGEE_TEST_CHECK(std::string(ImGui::Detail::GetDialogState(kSaveTitle).goto_path_input) == ".");

                            // First Escape closes Go-to-Path only
                            pressEscapeFrame(true);
                            stepSave();
                            pressEscapeFrame(false);
                            stepSave();
                            IMGEE_TEST_CHECK(ImGui::Detail::GetDialogState(kSaveTitle).goto_path_open == false);
                            IMGEE_TEST_CHECK(saveDlg == true);

                            // Second Escape closes SaveFileDialog
                            pressEscapeFrame(true);
                            stepSave();
                            pressEscapeFrame(false);
                            stepSave();
                            IMGEE_TEST_CHECK(saveDlg == false);

                            // Compile-check char* OpenFileDialog overload with confirm_label
                            bool openCharDlg = false;
                            char openBuf[128] = {0};
                            IMGEE_TEST_CHECK(!ImGui::OpenFileDialog("V170OpenCharCheck", &openCharDlg, openBuf, sizeof(openBuf), ".", nullptr, "Load"));
                        }
                    }

                    // 7zx. Single-ASCII Keycap Literal Preservation & InputText TimedTooltip Immediate Suppression:
                    //      1) TokenizeKbdLabel keeps "<", ">", "^", "V", "X" (and lowercase "v", "x") as literal non-icon
                    //         text segments while preserving bare icon names ("arrow-up", "undo") and UTF-8 glyphs ("\xE2\x86\x91").
                    //      2) TimedTooltip suppresses immediately on frame 0 (zero unhover_grace linger) when typing in an
                    //         active InputText (WantTextInput == true), for both implicit hover and explicit is_hovered = true.
                    {
                        // 1. Single-ASCII keycaps must NOT be hijacked as bare vector icons
                        const char* const kLiteralAsciiKeys[] = { "<", ">", "^", "V", "v", "X", "x", " V " };
                        for (const char* keyStr : kLiteralAsciiKeys) {
                            std::vector<ImGui::Detail::KbdSegment> segs;
                            ImGui::Detail::TokenizeKbdLabel(keyStr, keyStr + std::strlen(keyStr), segs);
                            IMGEE_TEST_CHECK(segs.size() == 1);
                            IMGEE_TEST_CHECK(!segs[0].is_icon);
                        }

                        // Multi-char bare icon names and UTF-8 arrow glyphs remain vector icons
                        {
                            std::vector<ImGui::Detail::KbdSegment> segsArrow;
                            const char* sArrow = "arrow-up";
                            ImGui::Detail::TokenizeKbdLabel(sArrow, sArrow + std::strlen(sArrow), segsArrow);
                            IMGEE_TEST_CHECK(segsArrow.size() == 1 && segsArrow[0].is_icon && segsArrow[0].text == "arrow-up");

                            std::vector<ImGui::Detail::KbdSegment> segsUtf8;
                            const char* sUtf8 = "\xE2\x86\x91"; // U+2191 UPWARDS ARROW
                            ImGui::Detail::TokenizeKbdLabel(sUtf8, sUtf8 + std::strlen(sUtf8), segsUtf8);
                            IMGEE_TEST_CHECK(segsUtf8.size() == 1 && segsUtf8[0].is_icon && segsUtf8[0].text == "arrow-up");
                        }

                        // 2. TimedTooltip immediate suppression when typing in an active InputText
                        {
                            ImGui::TimedTooltip::ClearActiveTooltip();
                            char inputBuf[64] = "hello";
                            ImVec2 inputCenter(0.0f, 0.0f);
                            ImGuiID inputId = 0;

                            auto setPtr = [&](const ImVec2& p, bool btnDown) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                                io.AddMousePosEvent(p.x, p.y);
                                io.AddMouseButtonEvent(0, btnDown);
#else
                                io.MousePos = p;
                                io.MouseDown[0] = btnDown;
#endif
                            };

                            auto runInputTooltipFrame = [&](bool explicitHovered, bool& outTooltipOpen) {
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(320.0f, 120.0f), ImGuiCond_Always);
                                ImGui::Begin("V170InputTooltipWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                ImGui::InputText("##v170_tt_input", inputBuf, sizeof(inputBuf));
                                inputId = ImGui::GetItemID();
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                const ImVec2 rMax = ImGui::GetItemRectMax();
                                inputCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                                ImGui::TimedTooltip::TooltipConfig cfg;
                                cfg.hover_delay_cycles = 6;
                                outTooltipOpen = explicitHovered
                                    ? ImGui::TimedTooltip::BeginStationaryTooltipProxy(inputId, true, &cfg)
                                    : ImGui::TimedTooltip::BeginStationaryTooltip(inputId, &cfg);
                                if (outTooltipOpen) {
                                    ImGui::TextUnformatted("Input help tooltip");
                                    ImGui::TimedTooltip::EndStationaryTooltip();
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };

                            // Hover InputText (without clicking it) long enough to display TimedTooltip
                            bool ttOpen = false;
                            setPtr(ImVec2(0.0f, 0.0f), false);
                            runInputTooltipFrame(false, ttOpen); // prime rect
                            setPtr(inputCenter, false);
                            for (int f = 0; f < 10; ++f) {
                                runInputTooltipFrame(false, ttOpen);
                            }
                            IMGEE_TEST_CHECK(ttOpen == true);

                            // Click into InputText -> tooltip must dismiss IMMEDIATELY on frame 0 (zero linger!)
                            setPtr(inputCenter, true);
                            runInputTooltipFrame(false, ttOpen);
                            IMGEE_TEST_CHECK(ttOpen == false);

                            // Release mouse button: InputText remains active with WantTextInput == true;
                            // both implicit hover and explicit is_hovered = true stay suppressed!
                            setPtr(inputCenter, false);
                            runInputTooltipFrame(false, ttOpen);
                            IMGEE_TEST_CHECK(io.WantTextInput == true);
                            IMGEE_TEST_CHECK(ttOpen == false);

                            runInputTooltipFrame(true, ttOpen);
                            IMGEE_TEST_CHECK(io.WantTextInput == true);
                            IMGEE_TEST_CHECK(ttOpen == false);

                            // Cleanup focus & mouse state (click empty space to deactivate InputText cleanly)
                            setPtr(ImVec2(5.0f, 5.0f), true);
                            runInputTooltipFrame(false, ttOpen);
                            setPtr(ImVec2(-FLT_MAX, -FLT_MAX), false);
                            runInputTooltipFrame(false, ttOpen);
                            ImGui::TimedTooltip::ClearActiveTooltip();
                        }
                    }

                    // 7zy. Unbounded Drag Wheel & Reset-Restore Fix (v1.7.1, widgets/imgui_mouse_wheel_controls.h):
                    //      1) Unbounded MouseWheelDrag (float & int, v_min == v_max == 0): wheel steps from
                    //         5.0 / -7.5 / 5 without snapping to 0.
                    //      2) Unbounded DragWithReset (float & int, v_min == v_max == 0, v_default = 1):
                    //         wheel steps cleanly; Reset -> Restore returns 5.0 / 5 (not 0).
                    //      3) Equal non-zero bounds (v_min == v_max == 5): stays pinned at 5.
                    //      4) ImGuiSliderFlags_ClampZeroRange (>= 19190): pins (0, 0) to 0.
                    {
                        IMGEE_TEST_CHECK(IMGEE_VERSION_NUM >= 10701);

                        auto setDragPtrWheel = [&](const ImVec2& p, bool btnDown, float wheelY) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                            io.AddMousePosEvent(p.x, p.y);
                            io.AddMouseButtonEvent(0, btnDown);
                            if (wheelY != 0.0f) io.AddMouseWheelEvent(0.0f, wheelY);
#else
                            io.MousePos = p;
                            io.MouseDown[0] = btnDown;
                            io.MouseWheel = wheelY;
#endif
                        };

                        // 1. Unbounded MouseWheelDrag (float positive, float negative, int)
                        {
                            float fPos = 5.0f;
                            float fNeg = -7.5f;
                            int   iPos = 5;
                            float fPinned = 5.0f;
                            int   iPinned = 5;
                            float fClampZero = 5.0f;
                            int   iClampZero = 5;

                            ImVec2 cFPos(0, 0), cFNeg(0, 0), cIPos(0, 0), cFPin(0, 0), cIPin(0, 0), cFCZ(0, 0), cICZ(0, 0);
                            auto runDragFrame = [&](const ImVec2& ptr, float wheelY) {
                                ImGui::ClearWheelGestureLock();
                                setDragPtrWheel(ptr, false, wheelY);
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(360.0f, 300.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowFocus();
                                ImGui::Begin("V171UnboundedDragWin", nullptr,
                                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                                ImGui::SetNextItemWidth(160.0f);
                                ImGui::MouseWheelDrag("FPos##v171", &fPos, 1.0f, 0.0f, 0.0f, "%.1f");
                                cFPos = ImVec2(ImGui::GetItemRectMin().x + 40.0f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);

                                ImGui::SetNextItemWidth(160.0f);
                                ImGui::MouseWheelDrag("FNeg##v171", &fNeg, 1.0f, 0.0f, 0.0f, "%.1f");
                                cFNeg = ImVec2(ImGui::GetItemRectMin().x + 40.0f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);

                                ImGui::SetNextItemWidth(160.0f);
                                ImGui::MouseWheelDrag("IPos##v171", &iPos, 1.0f, 0, 0);
                                cIPos = ImVec2(ImGui::GetItemRectMin().x + 40.0f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);

                                ImGui::SetNextItemWidth(160.0f);
                                ImGui::MouseWheelDrag("FPin##v171", &fPinned, 1.0f, 5.0f, 5.0f, "%.1f");
                                cFPin = ImVec2(ImGui::GetItemRectMin().x + 40.0f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);

                                ImGui::SetNextItemWidth(160.0f);
                                ImGui::MouseWheelDrag("IPin##v171", &iPinned, 1.0f, 5, 5);
                                cIPin = ImVec2(ImGui::GetItemRectMin().x + 40.0f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19190)
                                ImGui::SetNextItemWidth(160.0f);
                                ImGui::MouseWheelDrag("FCZ##v171", &fClampZero, 1.0f, 0.0f, 0.0f, "%.1f", ImGuiSliderFlags_ClampZeroRange);
                                cFCZ = ImVec2(ImGui::GetItemRectMin().x + 40.0f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);

                                ImGui::SetNextItemWidth(160.0f);
                                ImGui::MouseWheelDrag("ICZ##v171", &iClampZero, 1.0f, 0, 0, "%d", ImGuiSliderFlags_ClampZeroRange);
                                cICZ = ImVec2(ImGui::GetItemRectMin().x + 40.0f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
#endif
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };

                            auto wheelAt = [&](const ImVec2& pt, float wy) {
                                runDragFrame(pt, 0.0f); // hover target cleanly
                                runDragFrame(pt, wy);
                            };

                            runDragFrame(ImVec2(0, 0), 0.0f); // prime item rects

                            // Unbounded float +5.0 -> +6.0 -> +5.0
                            wheelAt(cFPos, +1.0f);
                            IMGEE_TEST_CHECK(std::fabs(fPos - 6.0f) < 0.01f);
                            wheelAt(cFPos, -1.0f);
                            IMGEE_TEST_CHECK(std::fabs(fPos - 5.0f) < 0.01f);

                            // Unbounded float -7.5 -> -8.5 -> -7.5
                            wheelAt(cFNeg, -1.0f);
                            IMGEE_TEST_CHECK(std::fabs(fNeg - (-8.5f)) < 0.01f);
                            wheelAt(cFNeg, +1.0f);
                            IMGEE_TEST_CHECK(std::fabs(fNeg - (-7.5f)) < 0.01f);

                            // Unbounded int 5 -> 6 -> 5
                            wheelAt(cIPos, +1.0f);
                            IMGEE_TEST_CHECK(iPos == 6);
                            wheelAt(cIPos, -1.0f);
                            IMGEE_TEST_CHECK(iPos == 5);

                            // Equal non-zero (5, 5) remains pinned at 5
                            wheelAt(cFPin, +1.0f);
                            IMGEE_TEST_CHECK(std::fabs(fPinned - 5.0f) < 0.01f);
                            wheelAt(cIPin, +1.0f);
                            IMGEE_TEST_CHECK(iPinned == 5);

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19190)
                            // ImGuiSliderFlags_ClampZeroRange pins (0, 0) to 0
                            wheelAt(cFCZ, +1.0f);
                            IMGEE_TEST_CHECK(std::fabs(fClampZero - 0.0f) < 0.01f);
                            wheelAt(cICZ, +1.0f);
                            IMGEE_TEST_CHECK(iClampZero == 0);
#else
                            (void)fClampZero; (void)iClampZero; (void)cFCZ; (void)cICZ;
#endif
                        }

                        // 2. Unbounded DragWithReset (float & int, v_min == v_max == 0, v_default = 1):
                        //    wheel steps cleanly; Reset -> Restore returns 5.0 / 5 (NOT 0!)
                        {
                            float fVal = 5.0f;
                            int   iVal = 5;
                            ImVec2 fDragPt(0, 0), fResetPt(0, 0);
                            ImVec2 iDragPt(0, 0), iResetPt(0, 0);

                            auto runResetDragFrame = [&](const ImVec2& ptr, bool btnDown, float wheelY) {
                                ImGui::ClearWheelGestureLock();
                                setDragPtrWheel(ptr, btnDown, wheelY);
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(360.0f, 180.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowFocus();
                                ImGui::Begin("V171DragResetWin", nullptr,
                                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                                ImGui::SetNextItemWidth(160.0f);
                                ImGui::DragWithReset("##f_unbounded_rst", &fVal, 1.0f, 1.0f, 0.0f, 0.0f, "%.1f");
                                {
                                    const ImVec2 rMin = ImGui::GetItemRectMin();
                                    const ImVec2 rMax = ImGui::GetItemRectMax();
                                    const float midY = (rMin.y + rMax.y) * 0.5f;
                                    fDragPt  = ImVec2(rMin.x + 40.0f, midY);
                                    fResetPt = ImVec2(rMax.x - 8.0f, midY);
                                }
                                ImGui::SetNextItemWidth(160.0f);
                                ImGui::DragWithReset("##i_unbounded_rst", &iVal, 1, 1.0f, 0, 0, "%d");
                                {
                                    const ImVec2 rMin = ImGui::GetItemRectMin();
                                    const ImVec2 rMax = ImGui::GetItemRectMax();
                                    const float midY = (rMin.y + rMax.y) * 0.5f;
                                    iDragPt  = ImVec2(rMin.x + 40.0f, midY);
                                    iResetPt = ImVec2(rMax.x - 8.0f, midY);
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };

                            auto clickResetAt = [&](const ImVec2& pt) {
                                runResetDragFrame(pt, false, 0.0f);
                                runResetDragFrame(pt, true,  0.0f);
                                runResetDragFrame(pt, false, 0.0f);
                            };

                            auto wheelResetDragAt = [&](const ImVec2& pt, float wy) {
                                runResetDragFrame(pt, false, 0.0f);
                                runResetDragFrame(pt, false, wy);
                            };

                            runResetDragFrame(ImVec2(0, 0), false, 0.0f);

                            // Wheel steps cleanly on unbounded DragWithReset
                            wheelResetDragAt(fDragPt, +1.0f);
                            IMGEE_TEST_CHECK(std::fabs(fVal - 6.0f) < 0.01f);
                            wheelResetDragAt(fDragPt, -1.0f);
                            IMGEE_TEST_CHECK(std::fabs(fVal - 5.0f) < 0.01f);

                            wheelResetDragAt(iDragPt, +1.0f);
                            IMGEE_TEST_CHECK(iVal == 6);
                            wheelResetDragAt(iDragPt, -1.0f);
                            IMGEE_TEST_CHECK(iVal == 5);

                            // Float Reset (5.0 -> 1.0) then Restore (1.0 -> 5.0, NOT 0.0!)
                            clickResetAt(fResetPt);
                            IMGEE_TEST_CHECK(std::fabs(fVal - 1.0f) < 0.01f);
                            clickResetAt(fResetPt);
                            IMGEE_TEST_CHECK(std::fabs(fVal - 5.0f) < 0.01f);

                            // Int Reset (5 -> 1) then Restore (1 -> 5, NOT 0!)
                            clickResetAt(iResetPt);
                            IMGEE_TEST_CHECK(iVal == 1);
                            clickResetAt(iResetPt);
                            IMGEE_TEST_CHECK(iVal == 5);

                            setDragPtrWheel(ImVec2(-FLT_MAX, -FLT_MAX), false, 0.0f);
                        }
                    }

                    // 7zz. v1.7.2 TimedTooltip Interaction-Suppression Latch, Release-Timed Cooldown,
                    //      Click-Pinned High-Water Bypass & MarkItemInteracted Widget Hooks:
                    {
                        IMGEE_TEST_CHECK(IMGEE_VERSION_NUM >= 10702);

                        // Verify additive default TooltipConfig field values:
                        {
                            ImGui::TimedTooltip::TooltipConfig defCfg;
                            IMGEE_TEST_CHECK(defCfg.suppress_after_interaction == true);
                            IMGEE_TEST_CHECK(std::fabs(defCfg.dismiss_cooldown_sec - 5.0f) < 0.001f);
                            IMGEE_TEST_CHECK(defCfg.pin_click_toggled_tooltips == true);
                            IMGEE_TEST_CHECK(std::fabs(defCfg.click_pin_timeout_multiplier - 2.0f) < 0.001f);
                        }

                        static bool s7zzHostMoving = false;
                        auto s7zzMovingCb = []() -> bool { return s7zzHostMoving; };
                        static bool s7zzHoverlessPointer = false;
                        auto s7zzHoverlessCb = []() -> bool { return s7zzHoverlessPointer; };

                        auto set7zzInput = [&](const ImVec2& pos, bool down, float wheelY) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                            io.AddMousePosEvent(pos.x, pos.y);
                            io.AddMouseButtonEvent(0, down);
                            if (wheelY != 0.0f) {
                                io.AddMouseWheelEvent(0.0f, wheelY);
                            }
#else
                            io.MousePos = pos;
                            io.MouseDown[0] = down;
                            io.MouseWheel = wheelY;
#endif
                        };

                        ImGui::TimedTooltip::TooltipConfig cfg7zz;
                        cfg7zz.hover_delay_cycles         = 4;
                        cfg7zz.max_display_cycles         = 20;
                        cfg7zz.grace_period_cycles        = 0;
                        cfg7zz.suppress_after_interaction = true;
                        cfg7zz.dismiss_cooldown_sec       = 5.0f;
                        cfg7zz.pin_click_toggled_tooltips = true;
                        ImGui::TimedTooltip::SetDefaultTooltipConfig(&cfg7zz);
                        ImGui::TimedTooltip::ClearActiveTooltip();

                        float sliderCVal = 0.5f;
                        float knobVal    = 0.5f;
                        float swrVal     = 0.5f;
                        bool  cbTxtVal   = true;
                        bool  cbMdVal    = true;
                        bool  cbWheelVal = true;
                        ImVec2 btnACenter(0, 0), btnBCenter(0, 0), sliderCCenter(0, 0);
                        ImVec2 linkDCenter(0, 0), knobCenter(0, 0), swrCenter(0, 0);
                        ImVec2 btnMdStaticCenter(0, 0), cbTxtCenter(0, 0), cbMdCenter(0, 0), cbWheelCenter(0, 0);
                        const ImVec2 emptyPt(420.0f, 320.0f);
                        ImGuiID btnAId = 0, btnBId = 0, sliderCId = 0, linkDId = 0;
                        ImGuiID btnMdStaticId = 0, cbTxtId = 0, cbMdId = 0, cbWheelId = 0;
                        ImGuiID activeTipId = 0;

                        auto run7zzFrame = [&](const ImVec2& ptr, bool down, float wheelY, float dt = 1.0f / 60.0f) {
                            set7zzInput(ptr, down, wheelY);
                            io.DeltaTime = dt;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(480.0f, 360.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowFocus();
                            ImGui::Begin("V172TooltipLatchWin", nullptr,
                                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                            StackSnapshot snap7zz = StackSnapshot::Capture();

                            (void)ImGui::Button("Action A##7zz_btnA", ImVec2(140.0f, 28.0f));
                            btnAId = ImGui::GetItemID();
                            {
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                const ImVec2 rMax = ImGui::GetItemRectMax();
                                btnACenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::Text("Tooltip for Action A");

                            ImGui::SameLine(0.0f, 20.0f);
                            (void)ImGui::Button("Neighbor B##7zz_btnB", ImVec2(140.0f, 28.0f));
                            btnBId = ImGui::GetItemID();
                            {
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                const ImVec2 rMax = ImGui::GetItemRectMax();
                                btnBCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::Text("Tooltip for Neighbor B");

                            ImGui::SetNextItemWidth(200.0f);
                            (void)ImGui::SliderFloat("Drag C##7zz_sliderC", &sliderCVal, 0.0f, 1.0f);
                            sliderCId = ImGui::GetItemID();
                            {
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                const ImVec2 rMax = ImGui::GetItemRectMax();
                                sliderCCenter = ImVec2(rMin.x + 80.0f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::Text("Tooltip for Drag C");

                            ImGui::TextUnformatted("Info Link D");
                            {
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                const ImVec2 rMax = ImGui::GetItemRectMax();
                                linkDCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::TextLink("Pinned Link D Tooltip");
                            if (linkDId == 0 && ImGui::TimedTooltip::GetActiveTooltipID() != 0 &&
                                ptr.x == linkDCenter.x && ptr.y == linkDCenter.y) {
                                linkDId = ImGui::TimedTooltip::GetActiveTooltipID();
                            }

                            (void)ImGui::Knob("Dial E##7zz_knobE", &knobVal, 0.0f, 1.0f, "%.0f%%", 18.0f, 0.05f);
                            {
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                knobCenter = ImVec2(rMin.x + 18.0f, rMin.y + 18.0f);
                            }
                            ImGui::TimedTooltip::Text("Tooltip for Dial E");

                            ImGui::SetNextItemWidth(200.0f);
                            (void)ImGui::SliderWithReset("Gain F##7zz_swrF", &swrVal, 0.5f, 0.0f, 1.0f);
                            {
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                const ImVec2 rMax = ImGui::GetItemRectMax();
                                swrCenter = ImVec2(rMin.x + 60.0f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::Text("Tooltip for Gain F");

                            (void)ImGui::Button("Static MD G##7zz_mdStatic", ImVec2(140.0f, 24.0f));
                            btnMdStaticId = ImGui::GetItemID();
                            {
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                const ImVec2 rMax = ImGui::GetItemRectMax();
                                btnMdStaticCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::TextMD("**Static** Markdown tip");

                            (void)ImGui::Checkbox("Skip Text##7zz_cbTxt", &cbTxtVal);
                            cbTxtId = ImGui::GetItemID();
                            {
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                const ImVec2 rMax = ImGui::GetItemRectMax();
                                cbTxtCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::Text(cbTxtVal ? "Checked tip" : "Unchecked tip");

                            ImGui::SameLine(0.0f, 16.0f);
                            (void)ImGui::Checkbox("Skip MD##7zz_cbMd", &cbMdVal);
                            cbMdId = ImGui::GetItemID();
                            {
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                const ImVec2 rMax = ImGui::GetItemRectMax();
                                cbMdCenter = ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::TextMD(cbMdVal ? "**Checked** tip" : "**Unchecked** tip");

                            (void)ImGui::MouseWheelCheckbox("Wheel MD##7zz_cbWheel", &cbWheelVal);
                            cbWheelId = ImGui::GetItemID();
                            {
                                const ImVec2 rMin = ImGui::GetItemRectMin();
                                const ImVec2 rMax = ImGui::GetItemRectMax();
                                cbWheelCenter = ImVec2(rMin.x + 8.0f, (rMin.y + rMax.y) * 0.5f);
                            }
                            ImGui::TimedTooltip::TextMD(cbWheelVal ? "**Wheel Checked** tip" : "**Wheel Unchecked** tip");

                            activeTipId = ImGui::TimedTooltip::GetActiveTooltipID();
                            snap7zz.VerifyBalanced("V172TooltipLatchWin");
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        // Initial layout frame at empty space:
                        run7zzFrame(emptyPt, false, 0.0f);
                        IMGEE_TEST_CHECK(btnAId != 0 && btnBId != 0 && sliderCId != 0);

                        // 1. Click-dismissing an open hover tooltip latches dismissed_until_unhover:
                        for (int f = 0; f < 6; ++f) run7zzFrame(btnACenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == btnAId);
                        // Click Button A (press + release):
                        run7zzFrame(btnACenter, true, 0.0f);
                        run7zzFrame(btnACenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == 0);
                        // Staying hovered > hover_delay_cycles (even with mouse wiggle) never re-opens it:
                        for (int f = 0; f < 15; ++f) {
                            const float dx = (f % 2 == 0) ? 1.5f : -1.5f;
                            run7zzFrame(ImVec2(btnACenter.x + dx, btnACenter.y), false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                        }

                        // 2. Unhovering and re-hovering within dismiss_cooldown_sec (5.0s) stays quiet on A,
                        //    while Neighbor B opens normally:
                        run7zzFrame(emptyPt, false, 0.0f, 0.25f);
                        run7zzFrame(emptyPt, false, 0.0f, 0.25f);
                        for (int f = 0; f < 8; ++f) {
                            run7zzFrame(btnACenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                        }
                        for (int f = 0; f < 6; ++f) run7zzFrame(btnBCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == btnBId);

                        // 3. Re-hovering after unhover + >= 5.0s cleanly re-arms A:
                        for (int f = 0; f < 6; ++f) run7zzFrame(emptyPt, false, 0.0f, 1.0f);
                        IMGEE_TEST_CHECK(activeTipId == 0);
                        for (int f = 0; f < 6; ++f) run7zzFrame(btnACenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == btnAId);
                        run7zzFrame(emptyPt, false, 0.0f);

                        // 4. Long 4s slider drag: cooldown counts from RELEASE, not initial grab:
                        run7zzFrame(sliderCCenter, false, 0.0f);
                        run7zzFrame(sliderCCenter, true, 0.0f, 0.05f);
                        for (int f = 0; f < 8; ++f) {
                            run7zzFrame(ImVec2(sliderCCenter.x + (float)(f + 1) * 3.0f, sliderCCenter.y), true, 0.0f, 0.5f);
                        }
                        // Release at +4.0s after grab:
                        run7zzFrame(ImVec2(sliderCCenter.x + 24.0f, sliderCCenter.y), false, 0.0f, 0.05f);
                        IMGEE_TEST_CHECK(activeTipId == 0);
                        // Unhover and wait 3.0s (+7.0s since grab, but only +3.0s since release!):
                        for (int f = 0; f < 6; ++f) run7zzFrame(emptyPt, false, 0.0f, 0.5f);
                        for (int f = 0; f < 7; ++f) {
                            run7zzFrame(sliderCCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                        }
                        // Wait another 2.5s (+5.5s since release) -> cleanly re-arms:
                        for (int f = 0; f < 5; ++f) run7zzFrame(emptyPt, false, 0.0f, 0.5f);
                        for (int f = 0; f < 6; ++f) run7zzFrame(sliderCCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == sliderCId);
                        run7zzFrame(emptyPt, false, 0.0f);

                        // 5a. 2D click-on-label + move off onto empty space (valid MousePos) dismisses after grace_period_cycles:
                        s7zzHoverlessPointer = false;
                        ImGui::TimedTooltip::SetHostHoverlessPointerCallback(s7zzHoverlessCb);
                        cfg7zz.grace_period_cycles = 3;
                        run7zzFrame(linkDCenter, false, 0.0f);
                        run7zzFrame(linkDCenter, true, 0.0f);
                        run7zzFrame(linkDCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(linkDId != 0);
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[linkDId].pinned_by_click == true);
                        // Moving off onto empty space in 2D survives grace_period_cycles (3) and dismisses on frame 4:
                        for (int f = 0; f < 3; ++f) {
                            run7zzFrame(emptyPt, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == linkDId);
                        }
                        run7zzFrame(emptyPt, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == 0);

                        // 5b. 2D click-on-label + (-FLT_MAX) window exit with HostHoverlessPointer == false dismisses immediately:
                        cfg7zz.grace_period_cycles = 10;
                        run7zzFrame(linkDCenter, false, 0.0f);
                        run7zzFrame(linkDCenter, true, 0.0f);
                        run7zzFrame(linkDCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        run7zzFrame(ImVec2(-FLT_MAX, -FLT_MAX), false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == 0);

                        // 5c. Click-dismiss latches so passive hover stays quiet, while explicit re-click bypasses latch/cooldown:
                        cfg7zz.grace_period_cycles = 0;
                        run7zzFrame(linkDCenter, false, 0.0f);
                        run7zzFrame(linkDCenter, true, 0.0f);
                        run7zzFrame(linkDCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        run7zzFrame(linkDCenter, true, 0.0f);
                        run7zzFrame(linkDCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == 0);
                        for (int f = 0; f < 8; ++f) {
                            run7zzFrame(linkDCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                        }
                        run7zzFrame(linkDCenter, true, 0.0f);
                        run7zzFrame(linkDCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[linkDId].pinned_by_click == true);

                        // 5d. Composite opening click-hold (ActiveId != tooltip_id while opening_click_held) does NOT
                        //     self-dismiss; activating a DIFFERENT widget on a subsequent frame dismisses immediately (0 grace):
                        run7zzFrame(emptyPt, true, 0.0f);
                        run7zzFrame(emptyPt, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == 0);
                        cfg7zz.grace_period_cycles = 10;
                        run7zzFrame(linkDCenter, false, 0.0f);
                        run7zzFrame(linkDCenter, true, 0.0f); // Opens on press; opening_click_held == true
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[linkDId].opening_click_held == true);
                        // Simulate inner composite child holding ActiveId != linkDId while opening LMB is still held:
                        GImGui->ActiveId = sliderCId;
                        run7zzFrame(linkDCenter, true, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        GImGui->ActiveId = 0;
                        run7zzFrame(linkDCenter, false, 0.0f); // Release opening click
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap()[linkDId].opening_click_held == false);
                        // Now press/activate Button A (a different widget) -> dismisses immediately with 0 grace!
                        run7zzFrame(btnACenter, true, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == 0);
                        run7zzFrame(btnACenter, false, 0.0f);
                        cfg7zz.grace_period_cycles = 0;

                        // 5e. VR wand click-on-label (HostHoverlessPointer == true, -FLT_MAX):
                        //     survives past 1x adaptive timeout and auto-expires cleanly at 2x (click_pin_timeout_multiplier),
                        //     and max_display_cycles < 0 still expires at the 60.0s wall-clock safety ceiling:
                        s7zzHoverlessPointer = true;
                        cfg7zz.max_display_cycles = 20;
                        cfg7zz.click_pin_timeout_multiplier = 2.0f;
                        // Measure 1x adaptive expiry count with pin_click_toggled_tooltips = false:
                        cfg7zz.pin_click_toggled_tooltips = false;
                        run7zzFrame(linkDCenter, false, 0.0f);
                        run7zzFrame(linkDCenter, true, 0.0f);
                        run7zzFrame(linkDCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        int vr1xFrames = 0;
                        while (activeTipId == linkDId && vr1xFrames < 60) {
                            run7zzFrame(ImVec2(-FLT_MAX, -FLT_MAX), false, 0.0f);
                            ++vr1xFrames;
                        }
                        IMGEE_TEST_CHECK(activeTipId == 0);
                        IMGEE_TEST_CHECK(vr1xFrames >= 4 && vr1xFrames <= 25);

                        // With pin_click_toggled_tooltips = true (2.0x), survives past 1x and expires at ~2x:
                        cfg7zz.pin_click_toggled_tooltips = true;
                        run7zzFrame(linkDCenter, false, 0.0f);
                        run7zzFrame(linkDCenter, true, 0.0f);
                        run7zzFrame(linkDCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        int vr2xFrames = 0;
                        while (activeTipId == linkDId && vr2xFrames < 80) {
                            run7zzFrame(ImVec2(-FLT_MAX, -FLT_MAX), false, 0.0f);
                            ++vr2xFrames;
                        }
                        IMGEE_TEST_CHECK(activeTipId == 0);
                        IMGEE_TEST_CHECK(vr2xFrames > vr1xFrames + 2);
                        IMGEE_TEST_CHECK(vr2xFrames <= vr1xFrames * 2 + 5);

                        // Unconditional 60.0s wall-clock safety cap even when max_display_cycles < 0:
                        cfg7zz.max_display_cycles = -1;
                        run7zzFrame(linkDCenter, false, 0.0f);
                        run7zzFrame(linkDCenter, true, 0.0f);
                        run7zzFrame(linkDCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        for (int f = 0; f < 5; ++f) {
                            run7zzFrame(ImVec2(-FLT_MAX, -FLT_MAX), false, 0.0f, 10.0f); // +50s
                            IMGEE_TEST_CHECK(activeTipId == linkDId);
                        }
                        run7zzFrame(ImVec2(-FLT_MAX, -FLT_MAX), false, 0.0f, 11.0f); // +61s -> safety cap fires!
                        IMGEE_TEST_CHECK(activeTipId == 0);

                        cfg7zz.max_display_cycles = 20;
                        ImGui::TimedTooltip::SetHostHoverlessPointerCallback(nullptr);
                        s7zzHoverlessPointer = false;

                        // 6. is_host_window_moving dismisses active tooltips WITHOUT latching or cooldown:
                        ImGui::TimedTooltip::SetHostWindowMovingCallback(s7zzMovingCb);
                        for (int f = 0; f < 6; ++f) run7zzFrame(btnBCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == btnBId);
                        s7zzHostMoving = true;
                        run7zzFrame(btnBCenter, false, 0.0f);
                        run7zzFrame(btnBCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == 0);
                        s7zzHostMoving = false;
                        // Still hovered on Button B with NO unhover and NO 5s wait -> re-arms immediately:
                        for (int f = 0; f < 6; ++f) run7zzFrame(btnBCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == btnBId);
                        ImGui::TimedTooltip::SetHostWindowMovingCallback(nullptr);
                        run7zzFrame(emptyPt, false, 0.0f);

                        // 7. MarkItemInteracted via wheel-consuming ImGee widgets (Knob + composite SliderWithReset):
                        //    Advance past any prior cooldown first, wheel-scroll both, confirm both stay latched:
                        for (int f = 0; f < 6; ++f) run7zzFrame(emptyPt, false, 0.0f, 1.0f);
                        ImGui::ClearWheelGestureLock();
                        run7zzFrame(knobCenter, false, 0.0f);
                        run7zzFrame(knobCenter, false, +1.0f);
                        for (int f = 0; f < 8; ++f) {
                            run7zzFrame(knobCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                        }
                        ImGui::ClearWheelGestureLock();
                        run7zzFrame(swrCenter, false, 0.0f);
                        run7zzFrame(swrCenter, false, +1.0f);
                        for (int f = 0; f < 8; ++f) {
                            run7zzFrame(swrCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                        }
                        // Unhover + wait >= 5.0s -> both Knob and SliderWithReset tooltips re-arm cleanly:
                        for (int f = 0; f < 6; ++f) run7zzFrame(emptyPt, false, 0.0f, 1.0f);
                        for (int f = 0; f < 6; ++f) run7zzFrame(knobCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId != 0);
                        run7zzFrame(emptyPt, false, 0.0f);
                        for (int f = 0; f < 6; ++f) run7zzFrame(swrCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId != 0);
                        run7zzFrame(emptyPt, false, 0.0f);

                        // 7b. Bypass dismiss_cooldown_sec when tooltip text changes, while preserving full 5.0s
                        //     cooldown when tooltip text is unchanged (both TimedTooltip::Text and TextMD):
                        {
                            // (a) Unchanged TextMD after click -> unhover + rehover at +1.0s stays suppressed by 5.0s cooldown:
                            for (int f = 0; f < 6; ++f) run7zzFrame(btnMdStaticCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == btnMdStaticId);
                            run7zzFrame(btnMdStaticCenter, true, 0.0f);
                            run7zzFrame(btnMdStaticCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                            run7zzFrame(emptyPt, false, 0.0f, 0.5f);
                            run7zzFrame(emptyPt, false, 0.0f, 0.5f); // +1.0s since click
                            for (int f = 0; f < 8; ++f) {
                                run7zzFrame(btnMdStaticCenter, false, 0.0f);
                                IMGEE_TEST_CHECK(activeTipId == 0);
                            }
                            run7zzFrame(emptyPt, false, 0.0f);

                            // (b) Plain TimedTooltip::Text checkbox click ("Checked tip" -> "Unchecked tip"):
                            //     staying hovered stays suppressed (dismissed_until_unhover), while unhover +
                            //     rehover at +0.5s bypasses dismiss_cooldown_sec and opens after hover_delay_cycles!
                            IMGEE_TEST_CHECK(cbTxtVal == true);
                            for (int f = 0; f < 6; ++f) run7zzFrame(cbTxtCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == cbTxtId);
                            run7zzFrame(cbTxtCenter, true, 0.0f);
                            run7zzFrame(cbTxtCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(cbTxtVal == false);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                            for (int f = 0; f < 10; ++f) {
                                run7zzFrame(cbTxtCenter, false, 0.0f);
                                IMGEE_TEST_CHECK(activeTipId == 0);
                            }
                            run7zzFrame(emptyPt, false, 0.0f, 0.25f);
                            run7zzFrame(emptyPt, false, 0.0f, 0.25f); // +0.5s since click
                            for (int f = 0; f < 6; ++f) run7zzFrame(cbTxtCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == cbTxtId);
                            run7zzFrame(emptyPt, false, 0.0f);

                            // (c) TimedTooltip::TextMD checkbox click ("**Checked** tip" -> "**Unchecked** tip"):
                            IMGEE_TEST_CHECK(cbMdVal == true);
                            for (int f = 0; f < 6; ++f) run7zzFrame(cbMdCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == cbMdId);
                            run7zzFrame(cbMdCenter, true, 0.0f);
                            run7zzFrame(cbMdCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(cbMdVal == false);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                            for (int f = 0; f < 10; ++f) {
                                run7zzFrame(cbMdCenter, false, 0.0f);
                                IMGEE_TEST_CHECK(activeTipId == 0);
                            }
                            run7zzFrame(emptyPt, false, 0.0f, 0.25f);
                            run7zzFrame(emptyPt, false, 0.0f, 0.25f); // +0.5s since click
                            for (int f = 0; f < 6; ++f) run7zzFrame(cbMdCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == cbMdId);
                            // Clicking a second time flips back ("**Unchecked** tip" -> "**Checked** tip") and bypasses again:
                            run7zzFrame(cbMdCenter, true, 0.0f);
                            run7zzFrame(cbMdCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(cbMdVal == true);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                            run7zzFrame(emptyPt, false, 0.0f, 0.5f);
                            for (int f = 0; f < 6; ++f) run7zzFrame(cbMdCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == cbMdId);
                            run7zzFrame(emptyPt, false, 0.0f);

                            // (d) Wheel-toggled MouseWheelCheckbox (MarkItemInteracted path) flipping TextMD:
                            ImGui::ClearWheelGestureLock();
                            IMGEE_TEST_CHECK(cbWheelVal == true);
                            for (int f = 0; f < 6; ++f) run7zzFrame(cbWheelCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == cbWheelId);
                            run7zzFrame(cbWheelCenter, false, -1.0f);
                            IMGEE_TEST_CHECK(cbWheelVal == false);
                            IMGEE_TEST_CHECK(activeTipId == 0);
                            for (int f = 0; f < 10; ++f) {
                                run7zzFrame(cbWheelCenter, false, 0.0f);
                                IMGEE_TEST_CHECK(activeTipId == 0);
                            }
                            run7zzFrame(emptyPt, false, 0.0f, 0.5f);
                            for (int f = 0; f < 6; ++f) run7zzFrame(cbWheelCenter, false, 0.0f);
                            IMGEE_TEST_CHECK(activeTipId == cbWheelId);
                            run7zzFrame(emptyPt, false, 0.0f);
                        }

                        // 8. Opt-out flags (suppress_after_interaction = false, pin_click_toggled_tooltips = false)
                        //    restore legacy behavior cleanly:
                        cfg7zz.suppress_after_interaction = false;
                        cfg7zz.pin_click_toggled_tooltips = false;
                        // Hover Button A -> open -> click dismiss -> stay hovered -> re-opens under legacy mode:
                        for (int f = 0; f < 6; ++f) run7zzFrame(btnACenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == btnAId);
                        run7zzFrame(btnACenter, true, 0.0f);
                        run7zzFrame(btnACenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == 0);
                        for (int f = 0; f < 6; ++f) run7zzFrame(btnACenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == btnAId);
                        run7zzFrame(emptyPt, false, 0.0f);
                        // Click Link D with pin_click_toggled_tooltips = false -> auto-hides after max_display_cycles:
                        run7zzFrame(linkDCenter, false, 0.0f);
                        run7zzFrame(linkDCenter, true, 0.0f);
                        run7zzFrame(linkDCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == linkDId);
                        for (int f = 0; f < 25; ++f) run7zzFrame(linkDCenter, false, 0.0f);
                        IMGEE_TEST_CHECK(activeTipId == 0);

                        ImGui::TimedTooltip::SetDefaultTooltipConfig(nullptr);
                        ImGui::TimedTooltip::ClearActiveTooltip();
                        set7zzInput(ImVec2(-FLT_MAX, -FLT_MAX), false, 0.0f);
                    }

                    // 7zza. v1.7.2 FileDialog Cleanup, Strict Filename Validation & Root Sandboxing
                    //       + Knob ImGuiKnobFlags_NoDetent / ImGuiKnobFlags_NoDetente Fix:
                    {
                        // 1. ValidateDialogFilename() unit checks
                        {
                            std::string clean, err;
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("   \t  ", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename(".", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("..", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("../../../kernel.bin", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("sub/file.txt", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("sub\\file.txt", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("bad<name.txt", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("bad>name.txt", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("bad:name.txt", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("bad\"name.txt", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("bad|name.txt", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("bad?name.txt", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename("bad*name.txt", clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename(std::string("ctrl\x07.txt"), clean, err) && !err.empty());
                            IMGEE_TEST_CHECK(!ImGui::Detail::ValidateDialogFilename(std::string("del\x7F.txt"), clean, err) && !err.empty());

                            IMGEE_TEST_CHECK(ImGui::Detail::ValidateDialogFilename("  notes.txt  ", clean, err) && clean == "notes.txt" && err.empty());
                            IMGEE_TEST_CHECK(ImGui::Detail::ValidateDialogFilename("my_file-01.lua", clean, err) && clean == "my_file-01.lua" && err.empty());
                            IMGEE_TEST_CHECK(ImGui::Detail::ValidateDialogFilename(".gitignore", clean, err) && clean == ".gitignore" && err.empty());
                        }

                        // 2. IsPathWithinRoot() lexical & exact segment boundary checks
                        {
                            IMGEE_TEST_CHECK(ImGui::Detail::IsPathWithinRoot("/foo/prefs", "/foo/prefs"));
                            IMGEE_TEST_CHECK(ImGui::Detail::IsPathWithinRoot("/foo/prefs/", "/foo/prefs"));
                            IMGEE_TEST_CHECK(ImGui::Detail::IsPathWithinRoot("/foo/prefs/sub/a.txt", "/foo/prefs"));
                            IMGEE_TEST_CHECK(ImGui::Detail::IsPathWithinRoot("/foo/prefs/sub/..", "/foo/prefs"));
                            IMGEE_TEST_CHECK(!ImGui::Detail::IsPathWithinRoot("/foo/prefs_evil", "/foo/prefs"));
                            IMGEE_TEST_CHECK(!ImGui::Detail::IsPathWithinRoot("/foo/prefs/../prefs_evil", "/foo/prefs"));
                            IMGEE_TEST_CHECK(!ImGui::Detail::IsPathWithinRoot("/foo/prefs/..", "/foo/prefs"));
                            IMGEE_TEST_CHECK(!ImGui::Detail::IsPathWithinRoot("/foo", "/foo/prefs"));
                            IMGEE_TEST_CHECK(ImGui::Detail::IsPathWithinRoot("G:/foo/prefs/sub", "G:/foo/prefs"));
                            IMGEE_TEST_CHECK(!ImGui::Detail::IsPathWithinRoot("G:/foo/prefs_other", "G:/foo/prefs"));
                            IMGEE_TEST_CHECK(!ImGui::Detail::IsPathWithinRoot("G:/foo/prefs/..", "G:/foo/prefs"));
                        }

                        // Create a temporary child directory in CWD for live OpenFileDialog/SaveFileDialog tests
                        const std::string childDirName = "imgee_smoke_sandbox_child";
#if defined(_WIN32)
                        (void)CreateDirectoryA(childDirName.c_str(), NULL);
#else
                        (void)mkdir(childDirName.c_str(), 0755);
#endif
                        IMGEE_TEST_CHECK(ImGui::Detail::DirectoryExists(childDirName));

                        auto set7zzaMouse = [&](const ImVec2& pos, bool down, float wheelY = 0.0f) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                            io.AddMousePosEvent(pos.x, pos.y);
                            io.AddMouseButtonEvent(0, down);
                            if (wheelY != 0.0f) io.AddMouseWheelEvent(0.0f, wheelY);
#else
                            io.MousePos = pos;
                            io.MouseDown[0] = down;
                            io.MouseWheel = wheelY;
#endif
                        };

                        // Helper: find an ImGui modal window's Up button / Confirm button position via layout
                        // and submit filename_input cleanly via live modal click.
                        // 3. Live OpenFileDialog filename validation + root sandboxing:
                        {
                            const char* kOpenValTitle = "V172OpenSandboxTest";
                            bool openDlg = true;
                            std::string chosenOpen;

                            auto stepOpen = [&](const ImVec2& pt, bool down) -> bool {
                                set7zzaMouse(pt, down);
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                bool res = ImGui::OpenFileDialog(kOpenValTitle, &openDlg, &chosenOpen,
                                                                 ".", nullptr, "Open", true);
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                                return res;
                            };

                            const ImVec2 offPt(4.0f, 4.0f);
                            IMGEE_TEST_CHECK(!stepOpen(offPt, false));
                            IMGEE_TEST_CHECK(!stepOpen(offPt, false));
                            IMGEE_TEST_CHECK(openDlg == true);

                            auto& stOpen = ImGui::Detail::GetDialogState(kOpenValTitle);
                            IMGEE_TEST_CHECK(stOpen.restrict_to_root == true);
                            IMGEE_TEST_CHECK(ImGui::Detail::IsAbsolutePath(stOpen.root_dir));
                            IMGEE_TEST_CHECK(ImGui::Detail::IsSameNormalizedPath(stOpen.current_dir, stOpen.root_dir));
                            const std::string savedRoot = stOpen.root_dir;

                            // Compute the modal's "Up" button and "Open" button coordinates directly from modal rect:
                            ImGuiWindow* modalWin = ImGui::FindWindowByName(kOpenValTitle);
                            IMGEE_TEST_CHECK(modalWin != nullptr);
                            const ImVec2 winPos  = modalWin->Pos;
                            const ImVec2 winSize = modalWin->Size;
                            const ImGuiStyle& st = ImGui::GetStyle();
                            const float frameH   = ImGui::GetFrameHeight();
                            // "Up" is now the ONLY left-most nav button (since "< Back" was removed):
                            const ImVec2 upBtnPt(winPos.x + st.WindowPadding.x + 12.0f,
                                                 winPos.y + frameH + st.WindowPadding.y + frameH * 0.5f);
                            // "Open" button sits on the bottom action row just below the file list + separator:
                            const float cancelW = 75.0f;
                            const float baseFooterH = (std::max)(42.0f, ImGui::GetFrameHeightWithSpacing() + st.ItemSpacing.y * 2.0f);
                            const float openBtnCenterX = winPos.x + winSize.x - st.WindowPadding.x - cancelW - st.ItemSpacing.x - 41.5f;
                            const float openBtnBaseY = winPos.y + winSize.y - st.WindowPadding.y - baseFooterH + st.ItemSpacing.y * 2.0f + frameH * 0.5f;

                            // Clicking disabled "Up" at root must NOT leave root_dir:
                            stepOpen(upBtnPt, false);
                            stepOpen(upBtnPt, true);
                            stepOpen(upBtnPt, false);
                            IMGEE_TEST_CHECK(ImGui::Detail::IsSameNormalizedPath(stOpen.current_dir, savedRoot));

                            // Sandbox Go-to-Path checks: reject "..", parent dir, and sibling prefix ("<root>_other")
                            stOpen.goto_path_open = true;
                            std::snprintf(stOpen.goto_path_input, sizeof(stOpen.goto_path_input), "..");
                            IMGEE_TEST_CHECK(!ImGui::Detail::TryApplyGotoPath(stOpen, false));
                            IMGEE_TEST_CHECK(stOpen.goto_path_error == "Access restricted to starting directory.");
                            IMGEE_TEST_CHECK(ImGui::Detail::IsSameNormalizedPath(stOpen.current_dir, savedRoot));

                            std::string parentDir = ImGui::Detail::GetParentDirectory(savedRoot);
                            if (!ImGui::Detail::IsSameNormalizedPath(parentDir, savedRoot)) {
                                std::snprintf(stOpen.goto_path_input, sizeof(stOpen.goto_path_input), "%s", parentDir.c_str());
                                IMGEE_TEST_CHECK(!ImGui::Detail::TryApplyGotoPath(stOpen, false));
                                IMGEE_TEST_CHECK(stOpen.goto_path_error == "Access restricted to starting directory.");
                            }

                            std::string siblingPrefix = savedRoot + "_other";
                            std::snprintf(stOpen.goto_path_input, sizeof(stOpen.goto_path_input), "%s", siblingPrefix.c_str());
                            IMGEE_TEST_CHECK(!ImGui::Detail::TryApplyGotoPath(stOpen, false));
                            IMGEE_TEST_CHECK(stOpen.goto_path_error == "Access restricted to starting directory.");

                            // Descending into child dir succeeds, then "../.." is rejected, and "Up" returns to root:
                            std::snprintf(stOpen.goto_path_input, sizeof(stOpen.goto_path_input), "%s", childDirName.c_str());
                            IMGEE_TEST_CHECK(ImGui::Detail::TryApplyGotoPath(stOpen, false));
                            IMGEE_TEST_CHECK(!ImGui::Detail::IsSameNormalizedPath(stOpen.current_dir, savedRoot));
                            IMGEE_TEST_CHECK(ImGui::Detail::IsPathWithinRoot(stOpen.current_dir, savedRoot));

                            stOpen.goto_path_open = true;
                            std::snprintf(stOpen.goto_path_input, sizeof(stOpen.goto_path_input), "../..");
                            IMGEE_TEST_CHECK(!ImGui::Detail::TryApplyGotoPath(stOpen, false));
                            IMGEE_TEST_CHECK(stOpen.goto_path_error == "Access restricted to starting directory.");
                            ImGui::Detail::ResetGotoPathState(stOpen);

                            // Clicking "Up" from child dir returns cleanly to root:
                            stepOpen(offPt, false);
                            stepOpen(upBtnPt, false);
                            stepOpen(upBtnPt, true);
                            stepOpen(upBtnPt, false);
                            IMGEE_TEST_CHECK(ImGui::Detail::IsSameNormalizedPath(stOpen.current_dir, savedRoot));

                            // Strict filename validation in OpenFileDialog: reject ".", "..", traversal,
                            // path separator, illegal char, nonexistent file, and directory target:
                            const char* badOpenNames[] = {
                                ".", "..", "../../../kernel.bin", "sub/file.txt", "bad:file.txt",
                                "imgee_definitely_missing_9999.txt", childDirName.c_str()
                            };
                            for (const char* bad : badOpenNames) {
                                stOpen.filename_error.clear();
                                std::snprintf(stOpen.filename_input, sizeof(stOpen.filename_input), "%s", bad);
                                // Re-render one clean frame so button Y matches no-error layout before clicking:
                                stepOpen(offPt, false);
                                const ImVec2 openBtnPt(openBtnCenterX, openBtnBaseY);
                                stepOpen(openBtnPt, false);
                                bool c1 = stepOpen(openBtnPt, true);
                                bool c2 = stepOpen(openBtnPt, false);
                                IMGEE_TEST_CHECK(!c1 && !c2);
                                IMGEE_TEST_CHECK(openDlg == true);
                                IMGEE_TEST_CHECK(!stOpen.filename_error.empty());
                            }

                            // Valid existing file (tempPngName) confirms cleanly and closes the modal:
                            stOpen.filename_error.clear();
                            std::snprintf(stOpen.filename_input, sizeof(stOpen.filename_input), "%s", tempPngName.c_str());
                            stepOpen(offPt, false);
                            const ImVec2 openBtnPt(openBtnCenterX, openBtnBaseY);
                            stepOpen(openBtnPt, false);
                            bool ok1 = stepOpen(openBtnPt, true);
                            bool ok2 = stepOpen(openBtnPt, false);
                            IMGEE_TEST_CHECK(ok1 || ok2);
                            IMGEE_TEST_CHECK(openDlg == false);
                            IMGEE_TEST_CHECK(stOpen.filename_error.empty());
                            IMGEE_TEST_CHECK(chosenOpen.find(tempPngName) != std::string::npos);
                        }

                        // 4. Live SaveFileDialog strict filename validation (before auto-extension + directory rejection):
                        {
                            const char* kSaveValTitle = "V172SaveValidationTest";
                            bool saveDlg = true;
                            std::string chosenSave;
                            const char* curExt = ".txt";

                            auto stepSave = [&](const ImVec2& pt, bool down) -> bool {
                                set7zzaMouse(pt, down);
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                bool res = ImGui::SaveFileDialog(kSaveValTitle, &saveDlg, &chosenSave,
                                                                 ".", "", curExt, "Save", true);
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                                return res;
                            };

                            const ImVec2 offPt(4.0f, 4.0f);
                            IMGEE_TEST_CHECK(!stepSave(offPt, false));
                            IMGEE_TEST_CHECK(!stepSave(offPt, false));
                            IMGEE_TEST_CHECK(saveDlg == true);

                            auto& stSave = ImGui::Detail::GetDialogState(kSaveValTitle);
                            ImGuiWindow* modalWin = ImGui::FindWindowByName(kSaveValTitle);
                            IMGEE_TEST_CHECK(modalWin != nullptr);
                            const ImVec2 winPos  = modalWin->Pos;
                            const ImVec2 winSize = modalWin->Size;
                            const ImGuiStyle& st = ImGui::GetStyle();
                            const float frameH   = ImGui::GetFrameHeight();
                            const float cancelW  = 75.0f;
                            const float baseFooterH = (std::max)(42.0f, ImGui::GetFrameHeightWithSpacing() + st.ItemSpacing.y * 2.0f);
                            const ImVec2 saveBtnPt(winPos.x + winSize.x - st.WindowPadding.x - cancelW - st.ItemSpacing.x - 41.5f,
                                                   winPos.y + winSize.y - st.WindowPadding.y - baseFooterH + st.ItemSpacing.y * 2.0f + frameH * 0.5f);

                            // Reject ".", "..", traversal, path separator, illegal chars (even with extensions = ".txt"!)
                            const char* badSaveNames[] = {
                                ".", "..", "../../../kernel.bin", "sub/file.txt", "bad*name.txt"
                            };
                            for (const char* bad : badSaveNames) {
                                stSave.filename_error.clear();
                                std::snprintf(stSave.filename_input, sizeof(stSave.filename_input), "%s", bad);
                                stepSave(offPt, false);
                                stepSave(saveBtnPt, false);
                                bool c1 = stepSave(saveBtnPt, true);
                                bool c2 = stepSave(saveBtnPt, false);
                                IMGEE_TEST_CHECK(!c1 && !c2);
                                IMGEE_TEST_CHECK(saveDlg == true);
                                IMGEE_TEST_CHECK(!stSave.filename_error.empty());
                            }

                            // Reject saving over an existing directory (extensions = nullptr so exact name is checked):
                            curExt = nullptr;
                            stSave.filename_error.clear();
                            std::snprintf(stSave.filename_input, sizeof(stSave.filename_input), "%s", childDirName.c_str());
                            stepSave(offPt, false);
                            stepSave(saveBtnPt, false);
                            bool d1 = stepSave(saveBtnPt, true);
                            bool d2 = stepSave(saveBtnPt, false);
                            IMGEE_TEST_CHECK(!d1 && !d2);
                            IMGEE_TEST_CHECK(saveDlg == true);
                            IMGEE_TEST_CHECK(!stSave.filename_error.empty());

                            // Valid filename with extensions = ".txt" auto-appends ".txt" and confirms cleanly:
                            curExt = ".txt";
                            stSave.filename_error.clear();
                            std::snprintf(stSave.filename_input, sizeof(stSave.filename_input), "imgee_valid_save_target");
                            stepSave(offPt, false);
                            stepSave(saveBtnPt, false);
                            bool s1 = stepSave(saveBtnPt, true);
                            bool s2 = stepSave(saveBtnPt, false);
                            IMGEE_TEST_CHECK(s1 || s2);
                            IMGEE_TEST_CHECK(saveDlg == false);
                            IMGEE_TEST_CHECK(stSave.filename_error.empty());
                            IMGEE_TEST_CHECK(chosenSave.find("imgee_valid_save_target.txt") != std::string::npos);

                            // Compile-check char* overloads with explicit restrict_to_starting_dir = true:
                            bool cOpenFlag = false, cSaveFlag = false;
                            char cBuf[256] = "";
                            IMGEE_TEST_CHECK(!ImGui::OpenFileDialog("V172OpenCharSandbox", &cOpenFlag, cBuf, sizeof(cBuf), ".", nullptr, "Open", true));
                            IMGEE_TEST_CHECK(!ImGui::SaveFileDialog("V172SaveCharSandbox", &cSaveFlag, cBuf, sizeof(cBuf), ".", "", nullptr, "Save", true));
                        }

                        // Remove temporary child directory cleanly
#if defined(_WIN32)
                        (void)RemoveDirectoryA(childDirName.c_str());
#else
                        (void)rmdir(childDirName.c_str());
#endif

                        // 5. DimmerKnob with ImGuiKnobFlags_NoDetent & ImGuiKnobFlags_NoDetente clamps at v_min
                        //    instead of snapping to OFF (while default DimmerKnob still snaps to OFF):
                        {
                            IMGEE_TEST_CHECK(ImGuiKnobFlags_NoDetent == ImGuiKnobFlags_NoDetente);
                            IMGEE_TEST_CHECK(ImGuiKnobFlags_NoDetent == (1 << 1));

                            float valWithDetent   = 0.12f;
                            float valNoDetent     = 0.12f;
                            float valNoDetente    = 0.12f;
                            ImVec2 ptWith(0, 0), ptNoDet(0, 0), ptNoDetE(0, 0);

                            auto runDetentFrame = [&](const ImVec2& ptr, bool down, float wheelY) {
                                ImGui::ClearWheelGestureLock();
                                set7zzaMouse(ptr, down, wheelY);
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(420.0f, 160.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowFocus();
                                ImGui::Begin("V172NoDetentWin", nullptr,
                                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                                (void)ImGui::DimmerKnob("##k_with_detent", &valWithDetent, 0.10f, 1.0f, 0.80f,
                                                        "%.0f%%", 18.0f, 0.05f, true, 0.0f, ImGuiKnobFlags_None);
                                {
                                    const ImVec2 mn = ImGui::GetItemRectMin();
                                    ptWith = ImVec2(mn.x + 18.0f, mn.y + 18.0f);
                                }
                                ImGui::SameLine(0.0f, 24.0f);
                                (void)ImGui::DimmerKnob("##k_no_detent", &valNoDetent, 0.10f, 1.0f, 0.80f,
                                                        "%.0f%%", 18.0f, 0.05f, true, 0.0f, ImGuiKnobFlags_NoDetent);
                                {
                                    const ImVec2 mn = ImGui::GetItemRectMin();
                                    ptNoDet = ImVec2(mn.x + 18.0f, mn.y + 18.0f);
                                }
                                ImGui::SameLine(0.0f, 24.0f);
                                (void)ImGui::DimmerKnob("##k_no_detente", &valNoDetente, 0.10f, 1.0f, 0.80f,
                                                        "%.0f%%", 18.0f, 0.05f, true, 0.0f, ImGuiKnobFlags_NoDetente);
                                {
                                    const ImVec2 mn = ImGui::GetItemRectMin();
                                    ptNoDetE = ImVec2(mn.x + 18.0f, mn.y + 18.0f);
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };

                            runDetentFrame(ImVec2(4.0f, 4.0f), false, 0.0f);

                            // Control knob (detent enabled): two downward wheel notches stop at v_min (0.10) then snap to OFF (0.0)
                            runDetentFrame(ptWith, false, 0.0f);
                            runDetentFrame(ptWith, false, -1.0f);
                            IMGEE_TEST_CHECK(std::fabs(valWithDetent - 0.10f) < 0.001f);
                            runDetentFrame(ptWith, false, -1.0f);
                            IMGEE_TEST_CHECK(std::fabs(valWithDetent - 0.0f) < 0.001f);

                            // ImGuiKnobFlags_NoDetent: repeated downward wheel notches clamp firmly at v_min (0.10), NEVER OFF
                            runDetentFrame(ptNoDet, false, 0.0f);
                            runDetentFrame(ptNoDet, false, -1.0f);
                            runDetentFrame(ptNoDet, false, -1.0f);
                            runDetentFrame(ptNoDet, false, -1.0f);
                            IMGEE_TEST_CHECK(std::fabs(valNoDetent - 0.10f) < 0.001f);

                            // ImGuiKnobFlags_NoDetente (legacy spelling): also clamps firmly at v_min (0.10), NEVER OFF
                            runDetentFrame(ptNoDetE, false, 0.0f);
                            runDetentFrame(ptNoDetE, false, -1.0f);
                            runDetentFrame(ptNoDetE, false, -1.0f);
                            runDetentFrame(ptNoDetE, false, -1.0f);
                            IMGEE_TEST_CHECK(std::fabs(valNoDetente - 0.10f) < 0.001f);

                            set7zzaMouse(ImVec2(-FLT_MAX, -FLT_MAX), false, 0.0f);
                        }

                        // 6. Detail::ElidePathLeft(): untouched short path, separator-snapped leaf preservation,
                        //    and UTF-8-safe character fallback on ultra-narrow widths:
                        {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::Begin("##V172ElidePathProbe");

                            const std::string shortPath = "/Users/pilot/Scripts";
                            IMGEE_TEST_CHECK(ImGui::Detail::ElidePathLeft(shortPath, 500.0f) == shortPath);
                            IMGEE_TEST_CHECK(ImGui::Detail::ElidePathLeft(shortPath, 0.0f) == shortPath);

                            const std::string longPath =
                                "/Volumes/InateckBrat2T/brat/X-Plane 12/Resources/plugins/FlyWithLua/Scripts (disabled)";
                            const std::string leafTail = ".../FlyWithLua/Scripts (disabled)";
                            const float leafW = ImGui::CalcTextSize(leafTail.c_str()).x;
                            const std::string elidedSep = ImGui::Detail::ElidePathLeft(longPath, leafW + 8.0f);
                            IMGEE_TEST_CHECK(elidedSep.compare(0, 4, ".../") == 0);
                            IMGEE_TEST_CHECK(elidedSep.find("Scripts (disabled)") != std::string::npos);
                            IMGEE_TEST_CHECK(ImGui::CalcTextSize(elidedSep.c_str()).x <= leafW + 8.0f);

                            // Ultra-narrow width with multi-byte UTF-8 leaf forces char-boundary fallback without
                            // ever landing on a UTF-8 continuation byte (0x80..0xBF):
                            const std::string utf8Path = "/root/caf\xC3\xA9_r\xC3\xA9sum\xC3\xA9_scripts";
                            const float narrowW = ImGui::CalcTextSize("..._scripts").x + 12.0f;
                            const std::string elidedUtf8 = ImGui::Detail::ElidePathLeft(utf8Path, narrowW);
                            IMGEE_TEST_CHECK(elidedUtf8.compare(0, 3, "...") == 0);
                            IMGEE_TEST_CHECK(elidedUtf8.size() > 3);
                            IMGEE_TEST_CHECK((static_cast<unsigned char>(elidedUtf8[3]) & 0xC0u) != 0x80u);
                            IMGEE_TEST_CHECK(ImGui::CalcTextSize(elidedUtf8.c_str()).x <= narrowW);

                            // Tiny width smaller than "..." returns "..."
                            IMGEE_TEST_CHECK(ImGui::Detail::ElidePathLeft(longPath, 2.0f) == "...");

                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }
                    }

                    // 7zzb. v1.7.2 Flush Anchored Popups, MenuStrip Caret Parity, Opaque Glass Popups
                    //       & WindowChrome Row-1 Drag-Track Visual Affordance:
                    {
                        auto set7zzbMouse = [&](const ImVec2& pos, bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                            io.AddMousePosEvent(pos.x, pos.y);
                            io.AddMouseButtonEvent(0, down);
#else
                            io.MousePos = pos;
                            io.MouseDown[0] = down;
#endif
                        };

                        // 1. OpenPopupAtItem auto-flush (-1.0f with 1px borders, 0.0f when borderless),
                        //    global default & explicit anchor_gap_y overrides, symmetric AboveItem/BelowItem,
                        //    and BeginStripMenu toggle-close + sibling hover-switch at -1.0f:
                        {
                            IMGEE_TEST_CHECK(ImGui::GetDefaultPopupAnchorGap() == FLT_MAX);
                            ImGui::MenuStripConfig defStripCfg;
                            IMGEE_TEST_CHECK(defStripCfg.anchorGapY == FLT_MAX);
                            IMGEE_TEST_CHECK(defStripCfg.opaquePopup == true);

                            ImGuiStyle& st = ImGui::GetStyle();
                            const float prevFrameBorder = st.FrameBorderSize;
                            const float prevPopupBorder = st.PopupBorderSize;

                            // 1a. Both borders 1.0f -> auto-flush = -1.0f (BelowItem & AboveItem symmetric)
                            st.FrameBorderSize = 1.0f;
                            st.PopupBorderSize = 1.0f;
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(40.0f, 120.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(420.0f, 180.0f), ImGuiCond_Always);
                            ImGui::Begin("V172FlushAnchorWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            (void)ImGui::Button("TrigBelow##7zzb");
                            const ImVec2 rBelowMax = ImGui::GetItemRectMax();
                            IMGEE_TEST_CHECK(ImGui::OpenPopupAtItem("##7zzb_pop_below", ImGuiPopupAnchor_BelowItem, ImGuiPopupAlign_Left));
                            const ImGui::Detail::AnchoredPopupState* stBelow = ImGui::Detail::FindPopupState(ImGui::GetID("##7zzb_pop_below"));
                            IMGEE_TEST_CHECK(stBelow != nullptr && std::fabs(stBelow->anchor_pos.y - (rBelowMax.y - 1.0f)) < 0.01f);

                            (void)ImGui::Button("TrigAbove##7zzb");
                            const ImVec2 rAboveMin = ImGui::GetItemRectMin();
                            IMGEE_TEST_CHECK(ImGui::OpenPopupAtItem("##7zzb_pop_above", ImGuiPopupAnchor_AboveItem, ImGuiPopupAlign_Left));
                            const ImGui::Detail::AnchoredPopupState* stAbove = ImGui::Detail::FindPopupState(ImGui::GetID("##7zzb_pop_above"));
                            IMGEE_TEST_CHECK(stAbove != nullptr && std::fabs(stAbove->anchor_pos.y - (rAboveMin.y + 1.0f)) < 0.01f);

                            // Explicit anchor_gap_y = +5.0f overrides auto-flush symmetrically:
                            (void)ImGui::Button("TrigExpBelow##7zzb");
                            const ImVec2 rExpBMax = ImGui::GetItemRectMax();
                            IMGEE_TEST_CHECK(ImGui::OpenPopupAtItem("##7zzb_pop_exp_b", ImGuiPopupAnchor_BelowItem, ImGuiPopupAlign_Left, 0, 5.0f));
                            const ImGui::Detail::AnchoredPopupState* stExpB = ImGui::Detail::FindPopupState(ImGui::GetID("##7zzb_pop_exp_b"));
                            IMGEE_TEST_CHECK(stExpB != nullptr && std::fabs(stExpB->anchor_pos.y - (rExpBMax.y + 5.0f)) < 0.01f);

                            (void)ImGui::Button("TrigExpAbove##7zzb");
                            const ImVec2 rExpAMin = ImGui::GetItemRectMin();
                            IMGEE_TEST_CHECK(ImGui::OpenPopupAtItem("##7zzb_pop_exp_a", ImGuiPopupAnchor_AboveItem, ImGuiPopupAlign_Left, 0, 5.0f));
                            const ImGui::Detail::AnchoredPopupState* stExpA = ImGui::Detail::FindPopupState(ImGui::GetID("##7zzb_pop_exp_a"));
                            IMGEE_TEST_CHECK(stExpA != nullptr && std::fabs(stExpA->anchor_pos.y - (rExpAMin.y - 5.0f)) < 0.01f);

                            // Borderless (FrameBorderSize == 0.0f) -> auto-flush = 0.0f:
                            st.FrameBorderSize = 0.0f;
                            (void)ImGui::Button("TrigNoBorder##7zzb");
                            const ImVec2 rNbMax = ImGui::GetItemRectMax();
                            IMGEE_TEST_CHECK(ImGui::OpenPopupAtItem("##7zzb_pop_nb", ImGuiPopupAnchor_BelowItem, ImGuiPopupAlign_Left));
                            const ImGui::Detail::AnchoredPopupState* stNb = ImGui::Detail::FindPopupState(ImGui::GetID("##7zzb_pop_nb"));
                            IMGEE_TEST_CHECK(stNb != nullptr && std::fabs(stNb->anchor_pos.y - rNbMax.y) < 0.01f);

                            // Global SetDefaultPopupAnchorGap(3.0f) respected when anchor_gap_y == FLT_MAX:
                            ImGui::SetDefaultPopupAnchorGap(3.0f);
                            IMGEE_TEST_CHECK(std::fabs(ImGui::GetDefaultPopupAnchorGap() - 3.0f) < 0.001f);
                            (void)ImGui::Button("TrigGlobGap##7zzb");
                            const ImVec2 rGlobMax = ImGui::GetItemRectMax();
                            IMGEE_TEST_CHECK(ImGui::OpenPopupAtItem("##7zzb_pop_glob", ImGuiPopupAnchor_BelowItem, ImGuiPopupAlign_Left));
                            const ImGui::Detail::AnchoredPopupState* stGlob = ImGui::Detail::FindPopupState(ImGui::GetID("##7zzb_pop_glob"));
                            IMGEE_TEST_CHECK(stGlob != nullptr && std::fabs(stGlob->anchor_pos.y - (rGlobMax.y + 3.0f)) < 0.01f);
                            ImGui::SetDefaultPopupAnchorGap(FLT_MAX);

                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();

                            // 1b. BeginStripMenu toggle-close & sibling hover-switch work cleanly at auto-flush (-1.0f):
                            st.FrameBorderSize = 1.0f;
                            st.PopupBorderSize = 1.0f;
                            ImVec2 ptStripA(0, 0), ptStripB(0, 0);
                            bool stripAOpen = false, stripBOpen = false;
                            auto runFlushStripFrame = [&](const ImVec2& mPos, bool down) {
                                set7zzbMouse(mPos, down);
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(420.0f, 220.0f), ImGuiCond_Always);
                                ImGui::Begin("V172FlushStripWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                ImGui::MenuStripConfig sc;
                                sc.anchor = ImGuiPopupAnchor_BelowItem;
                                sc.align  = ImGuiPopupAlign_Left;
                                stripAOpen = false;
                                stripBOpen = false;
                                if (ImGui::BeginMenuStrip("##7zzb_flush_strip", &sc)) {
                                    if (ImGui::BeginStripMenu("Alpha##7zzb_a")) {
                                        stripAOpen = true;
                                        ImGui::MenuItem("A1");
                                        ImGui::EndStripMenu();
                                    }
                                    if (ptStripA.x == 0.0f) {
                                        const ImVec2 mn = ImGui::GetItemRectMin();
                                        const ImVec2 mx = ImGui::GetItemRectMax();
                                        ptStripA = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                                    }
                                    if (ImGui::BeginStripMenu("Beta##7zzb_b")) {
                                        stripBOpen = true;
                                        ImGui::MenuItem("B1");
                                        ImGui::EndStripMenu();
                                    }
                                    if (ptStripB.x == 0.0f) {
                                        const ImVec2 mn = ImGui::GetItemRectMin();
                                        const ImVec2 mx = ImGui::GetItemRectMax();
                                        ptStripB = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                                    }
                                    ImGui::EndMenuStrip();
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };

                            runFlushStripFrame(ImVec2(4, 4), false);
                            // Click Alpha -> opens
                            runFlushStripFrame(ptStripA, false);
                            runFlushStripFrame(ptStripA, true);
                            runFlushStripFrame(ptStripA, false);
                            IMGEE_TEST_CHECK(stripAOpen && !stripBOpen);
                            // Glide onto sibling Beta -> hover-switches cleanly at -1.0f flush overlap
                            runFlushStripFrame(ptStripB, false);
                            runFlushStripFrame(ptStripB, false);
                            IMGEE_TEST_CHECK(!stripAOpen && stripBOpen);
                            // Muscle-memory click on open Beta -> toggle-closes cleanly
                            runFlushStripFrame(ptStripB, true);
                            runFlushStripFrame(ptStripB, false);
                            runFlushStripFrame(ptStripB, false);
                            IMGEE_TEST_CHECK(!stripAOpen && !stripBOpen);

                            st.FrameBorderSize = prevFrameBorder;
                            st.PopupBorderSize = prevPopupBorder;
                        }

                        // 2. BeginStripMenu honoring SetDefaultPulldownCaret() (stable width across open/close + fallback):
                        {
                            float wDefault = 0.0f, wCustomClosed = 0.0f, wCustomOpen = 0.0f, wFallback = 0.0f;
                            ImVec2 ptCaretBtn(0, 0);
                            bool caretMenuOpen = false;
                            auto runCaretStripFrame = [&](const ImVec2& mPos, bool down, float& outBtnW) {
                                set7zzbMouse(mPos, down);
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(360.0f, 160.0f), ImGuiCond_Always);
                                ImGui::Begin("V172StripCaretWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                ImGui::MenuStripConfig sc;
                                sc.anchor = ImGuiPopupAnchor_BelowItem;
                                sc.align  = ImGuiPopupAlign_Left;
                                caretMenuOpen = false;
                                if (ImGui::BeginMenuStrip("##7zzb_caret_strip", &sc)) {
                                    if (ImGui::BeginStripMenu("Menu##7zzb_cm")) {
                                        caretMenuOpen = true;
                                        ImGui::MenuItem("Entry");
                                        ImGui::EndStripMenu();
                                    }
                                    const ImVec2 mn = ImGui::GetItemRectMin();
                                    const ImVec2 mx = ImGui::GetItemRectMax();
                                    outBtnW = mx.x - mn.x;
                                    if (ptCaretBtn.x == 0.0f) {
                                        ptCaretBtn = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                                    }
                                    ImGui::EndMenuStrip();
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };

                            ImGui::SetDefaultPulldownCaret(nullptr, nullptr);
                            runCaretStripFrame(ImVec2(4, 4), false, wDefault);

                            // Set asymmetric down/up custom carets -> button width uses max(down, up) and stays stable!
                            ImGui::SetDefaultPulldownCaret("v", "^^^^");
                            runCaretStripFrame(ImVec2(4, 4), false, wCustomClosed);
                            IMGEE_TEST_CHECK(wCustomClosed > wDefault);
                            runCaretStripFrame(ptCaretBtn, false, wCustomClosed);
                            runCaretStripFrame(ptCaretBtn, true, wCustomOpen);
                            runCaretStripFrame(ptCaretBtn, false, wCustomOpen);
                            IMGEE_TEST_CHECK(caretMenuOpen);
                            IMGEE_TEST_CHECK(std::fabs(wCustomOpen - wCustomClosed) < 0.01f);

                            // Close & clear custom caret -> reverts cleanly to default width
                            runCaretStripFrame(ImVec2(4, 4), true, wCustomOpen);
                            runCaretStripFrame(ImVec2(4, 4), false, wCustomOpen);
                            ImGui::SetDefaultPulldownCaret(nullptr, nullptr);
                            runCaretStripFrame(ImVec2(4, 4), false, wFallback);
                            IMGEE_TEST_CHECK(std::fabs(wFallback - wDefault) < 0.01f);
                        }

                        // 3. BeginAnchoredPopup with PopupBg.w = 0.35f renders opaque (alpha == 1.0f) by default
                        //    and translucent when opaque_popup = false, with balanced ColorStack on open & closed frames:
                        {
                            ImGuiStyle& st = ImGui::GetStyle();
                            const ImVec4 prevPopBg = st.Colors[ImGuiCol_PopupBg];
                            st.Colors[ImGuiCol_PopupBg] = ImVec4(0.15f, 0.18f, 0.22f, 0.35f);

                            auto testPopupOpacity = [&](const char* popId, bool opaqueFlag, int& outBgAlpha) {
                                outBgAlpha = -1;
                                // Frame 1 (closed): verify ColorStack balanced when popup is closed
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(320.0f, 160.0f), ImGuiCond_Always);
                                ImGui::Begin("V172OpaquePopWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                const int csClosedBefore = GImGui->ColorStack.Size;
                                IMGEE_TEST_CHECK(!ImGui::BeginAnchoredPopup(popId, 0, opaqueFlag));
                                IMGEE_TEST_CHECK(GImGui->ColorStack.Size == csClosedBefore);
                                (void)ImGui::Button("Opener##7zzb_op");
                                IMGEE_TEST_CHECK(ImGui::OpenPopupAtItem(popId, ImGuiPopupAnchor_BelowItem, ImGuiPopupAlign_Left));
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();

                                // Frame 2 (open): inspect rendered popup bg vertex alpha & ColorStack balance
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(320.0f, 160.0f), ImGuiCond_Always);
                                ImGui::Begin("V172OpaquePopWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                const int csOpenBefore = GImGui->ColorStack.Size;
                                const bool opened = ImGui::BeginAnchoredPopup(popId, 0, opaqueFlag);
                                IMGEE_TEST_CHECK(opened);
                                IMGEE_TEST_CHECK(GImGui->ColorStack.Size == csOpenBefore);
                                if (opened) {
                                    ImDrawList* pdl = ImGui::GetWindowDrawList();
                                    if (pdl && pdl->VtxBuffer.Size > 0) {
                                        outBgAlpha = static_cast<int>((pdl->VtxBuffer[0].col >> IM_COL32_A_SHIFT) & 0xFFu);
                                    }
                                    ImGui::TextUnformatted("Popup body");
                                    ImGui::CloseCurrentPopup();
                                    ImGui::EndPopup();
                                }
                                IMGEE_TEST_CHECK(GImGui->ColorStack.Size == csOpenBefore);
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };

                            int alphaOpaque = -1, alphaTranslucent = -1;
                            testPopupOpacity("##7zzb_pop_opaque", true, alphaOpaque);
                            testPopupOpacity("##7zzb_pop_trans", false, alphaTranslucent);
                            IMGEE_TEST_CHECK(alphaOpaque == 255);
                            IMGEE_TEST_CHECK(alphaTranslucent >= 75 && alphaTranslucent <= 105);

                            st.Colors[ImGuiCol_PopupBg] = prevPopBg;
                        }

                        // 4. DrawWindowChromeRow1 subtle drag-track visual affordance:
                        //    paints behind title in-sim (show_drag_bar = true), skips when show_drag_bar = false,
                        //    is_popped_out = true, or is_in_vr = true, and paints grab pill when title is empty:
                        {
                            ImGui::WindowChromeConfig defWc;
                            IMGEE_TEST_CHECK(defWc.show_drag_bar == true);

                            auto measureRow1Vtx = [&](const char* title, bool showDragBar, bool poppedOut, bool inVr) -> int {
                                set7zzbMouse(ImVec2(4.0f, 4.0f), false);
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(420.0f, 160.0f), ImGuiCond_Always);
                                ImGui::Begin("V172DragBarWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                ImDrawList* dl = ImGui::GetWindowDrawList();
                                const int v0 = dl->VtxBuffer.Size;
                                ImGui::WindowChromeConfig wc;
                                wc.title = title;
                                wc.show_drag_bar = showDragBar;
                                wc.enable_popout_button = false; // Keep button count constant across inVr/poppedOut
                                ImGui::WindowChromeHost host;
                                host.is_popped_out = poppedOut;
                                host.is_in_vr      = inVr;
                                ImGui::WindowChromeState wst;
                                ImGui::WindowChromeActions act;
                                ImGui::DrawWindowChromeRow1(wc, host, wst, act, false);
                                const int vDelta = dl->VtxBuffer.Size - v0;
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                                return vDelta;
                            };

                            const int vTitleNoBar   = measureRow1Vtx("Demo Window", false, false, false);
                            const int vTitleWithBar = measureRow1Vtx("Demo Window", true,  false, false);
                            const int vTitlePopOut  = measureRow1Vtx("Demo Window", true,  true,  false);
                            const int vTitleInVr    = measureRow1Vtx("Demo Window", true,  false, true);
                            IMGEE_TEST_CHECK(vTitleWithBar > vTitleNoBar);
                            IMGEE_TEST_CHECK(vTitlePopOut == 0);
                            IMGEE_TEST_CHECK(vTitleInVr   == vTitleNoBar);

                            // Empty title adds both track rect + centered grab pill vertices:
                            const int vEmptyNoBar   = measureRow1Vtx("", false, false, false);
                            const int vEmptyWithBar = measureRow1Vtx("", true,  false, false);
                            IMGEE_TEST_CHECK((vEmptyWithBar - vEmptyNoBar) > (vTitleWithBar - vTitleNoBar));
                        }

                        set7zzbMouse(ImVec2(-FLT_MAX, -FLT_MAX), false);
                    }

                    // 7zzc. v1.7.2 Rich BeginStripMenu Wheel Fix, Slide-to-Fit Anchored Popups
                    //       & Proportional Compact Checkboxes:
                    {
                        auto set7zzcInput = [&](const ImVec2& pos, bool down, float wheelY) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                            io.AddMousePosEvent(pos.x, pos.y);
                            io.AddMouseButtonEvent(0, down);
                            if (wheelY != 0.0f) io.AddMouseWheelEvent(0.0f, wheelY);
#else
                            io.MousePos = pos;
                            io.MouseDown[0] = down;
                            io.MouseWheel = wheelY;
#endif
                        };

                        // 1. Rich BeginStripMenu popover (0 MenuItemLink items) must NOT consume io.MouseWheel
                        //    or force ResizeNS, while a MenuItemLink strip menu still wheel-navs cleanly:
                        {
                            bool richChk = false;
                            ImVec2 ptRichTrig(0, 0), ptLinkTrig(0, 0);
                            ImVec2 ptRichChkBox(0, 0), ptRichChild(0, 0), ptLinkBody(0, 0);
                            bool richOpen = false, linkOpen = false;
                            float childScrollY = 0.0f;
                            ImGuiMouseCursor cursorInsideRich = ImGuiMouseCursor_Arrow;
                            ImGui::MenuStripState richStripSt;

                            auto run7zzcStripFrame = [&](const ImVec2& mPos, bool down, float wheelY) {
                                ImGui::ClearWheelGestureLock();
                                set7zzcInput(mPos, down, wheelY);
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(420.0f, 220.0f), ImGuiCond_Always);
                                ImGui::Begin("V172RichStripWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                ImGui::MenuStripConfig sc;
                                sc.anchor = ImGuiPopupAnchor_BelowItem;
                                sc.align  = ImGuiPopupAlign_Left;
                                IMGEE_TEST_CHECK(sc.clampToViewport == true);
                                richOpen = false;
                                linkOpen = false;
                                if (ImGui::BeginMenuStrip("##7zzc_strip", &sc, &richStripSt)) {
                                    if (ImGui::BeginStripMenu("Scripts##7zzc_rich")) {
                                        richOpen = true;
                                        cursorInsideRich = ImGui::GetMouseCursor();
                                        ImGui::MouseWheelCheckbox("Enable Script##7zzc_rchk", &richChk);
                                        {
                                            const ImVec2 mn = ImGui::GetItemRectMin();
                                            const ImVec2 mx = ImGui::GetItemRectMax();
                                            ptRichChkBox = ImVec2(mn.x + 6.0f, (mn.y + mx.y) * 0.5f);
                                        }
                                        ImGui::BeginChild("##7zzc_rich_child", ImVec2(180.0f, 50.0f));
                                        {
                                            const ImVec2 cPos = ImGui::GetWindowPos();
                                            const ImVec2 cSz  = ImGui::GetWindowSize();
                                            ptRichChild = ImVec2(cPos.x + cSz.x * 0.5f, cPos.y + cSz.y * 0.5f);
                                        }
                                        childScrollY = ImGui::GetScrollY();
                                        for (int r = 0; r < 15; ++r) {
                                            ImGui::Text("Script Row %d", r);
                                        }
                                        ImGui::EndChild();
                                        ImGui::EndStripMenu();
                                    }
                                    if (ptRichTrig.x == 0.0f) {
                                        const ImVec2 mn = ImGui::GetItemRectMin();
                                        const ImVec2 mx = ImGui::GetItemRectMax();
                                        ptRichTrig = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                                    }

                                    if (ImGui::BeginStripMenu("Actions##7zzc_links")) {
                                        linkOpen = true;
                                        const ImVec2 pPos = ImGui::GetWindowPos();
                                        const ImVec2 pSz  = ImGui::GetWindowSize();
                                        ptLinkBody = ImVec2(pPos.x + pSz.x * 0.5f, pPos.y + pSz.y * 0.5f);
                                        (void)ImGui::MenuItemLink("Reload All");
                                        (void)ImGui::MenuItemLink("Debug Info");
                                        (void)ImGui::MenuItemLink("Settings");
                                        ImGui::EndStripMenu();
                                    }
                                    if (ptLinkTrig.x == 0.0f) {
                                        const ImVec2 mn = ImGui::GetItemRectMin();
                                        const ImVec2 mx = ImGui::GetItemRectMax();
                                        ptLinkTrig = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                                    }
                                    ImGui::EndMenuStrip();
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };

                            run7zzcStripFrame(ImVec2(4.0f, 4.0f), false, 0.0f);
                            // Click rich "Scripts" popover to open
                            run7zzcStripFrame(ptRichTrig, false, 0.0f);
                            run7zzcStripFrame(ptRichTrig, true,  0.0f);
                            run7zzcStripFrame(ptRichTrig, false, 0.0f);
                            run7zzcStripFrame(ptRichChkBox, false, 0.0f);
                            IMGEE_TEST_CHECK(richOpen && !linkOpen);
                            IMGEE_TEST_CHECK(richStripSt._wheel_nav_item_count == 0);
                            // Wheel over MouseWheelCheckbox inside rich popover: BeginStripMenu does NOT steal wheel
                            // or force ResizeNS, so MouseWheelCheckbox toggles cleanly and nav index stays -1:
                            run7zzcStripFrame(ptRichChkBox, false, +1.0f);
                            IMGEE_TEST_CHECK(richOpen);
                            IMGEE_TEST_CHECK(richChk == true);
                            IMGEE_TEST_CHECK(cursorInsideRich != ImGuiMouseCursor_ResizeNS);
                            IMGEE_TEST_CHECK(richStripSt._wheel_nav_index == -1);
                            IMGEE_TEST_CHECK(!ImGui::Detail::GetLinkClickToggleState().wheel_latched);
                            // Wheel inside scrollable BeginChild scrolls the child cleanly:
                            run7zzcStripFrame(ptRichChild, false, 0.0f);
                            run7zzcStripFrame(ptRichChild, false, -1.0f);
                            run7zzcStripFrame(ptRichChild, false, 0.0f);
                            IMGEE_TEST_CHECK(childScrollY > 0.0f);
                            IMGEE_TEST_CHECK(cursorInsideRich != ImGuiMouseCursor_ResizeNS);

                            // Switch to sibling "Actions" (3 MenuItemLink items) and verify wheel-nav still works cleanly
                            run7zzcStripFrame(ptLinkTrig, false, 0.0f);
                            run7zzcStripFrame(ptLinkTrig, false, 0.0f);
                            run7zzcStripFrame(ptLinkBody, false, 0.0f);
                            IMGEE_TEST_CHECK(!richOpen && linkOpen);
                            IMGEE_TEST_CHECK(richStripSt._wheel_nav_item_count == 3);
                            run7zzcStripFrame(ptLinkBody, false, -1.0f);
                            IMGEE_TEST_CHECK(richStripSt._wheel_nav_index == 0);
                            // Dismiss strip cleanly
                            run7zzcStripFrame(ImVec2(4.0f, 4.0f), true,  0.0f);
                            run7zzcStripFrame(ImVec2(4.0f, 4.0f), false, 0.0f);
                        }

                        // 2. BeginAnchoredPopup Best-Fit Horizontal Slide (SlideToFit) across Auto/Left/Right/Center
                        //    including Frame-1 clamping with SetNextWindowSizeConstraints:
                        {
                            const ImVec2 savedDisp = io.DisplaySize;
                            io.DisplaySize = ImVec2(830.0f, 600.0f);
                            const float pad = (std::max)(4.0f, ImGui::GetStyle().DisplayWindowPadding.x);

                            auto testSlideCase = [&](const char* popId,
                                                     float btnX,
                                                     float btnW,
                                                     float popW,
                                                     ImGuiPopupAlign align,
                                                     bool clampFlag,
                                                     float& outFrame1X,
                                                     float& outFrame2X) {
                                outFrame1X = -9999.0f;
                                outFrame2X = -9999.0f;

                                // Frame 0: open popup anchored to button at [btnX, btnX + btnW]
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(830.0f, 200.0f), ImGuiCond_Always);
                                ImGui::Begin("V172SlideHostWin", nullptr,
                                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDecoration);
                                ImGui::SetCursorScreenPos(ImVec2(btnX, 20.0f));
                                (void)ImGui::Button("AnchorBtn##7zzc", ImVec2(btnW, 24.0f));
                                IMGEE_TEST_CHECK(ImGui::OpenPopupAtItem(popId, ImGuiPopupAnchor_BelowItem, align));
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();

                                // Frame 1 (last_size.x == 0 -> uses PeekNextWindowMinOrExplicitWidth!) & Frame 2:
                                for (int step = 0; step < 2; ++step) {
                                    io.DeltaTime = 1.0f / 60.0f;
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(830.0f, 200.0f), ImGuiCond_Always);
                                    ImGui::Begin("V172SlideHostWin", nullptr,
                                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDecoration);
                                    ImGui::SetNextWindowSizeConstraints(ImVec2(popW, 60.0f), ImVec2(popW, 180.0f));
                                    if (ImGui::BeginAnchoredPopup(popId, 0, true, clampFlag)) {
                                        if (step == 0) outFrame1X = ImGui::GetWindowPos().x;
                                        else           outFrame2X = ImGui::GetWindowPos().x;
                                        ImGui::Dummy(ImVec2(popW - 16.0f, 40.0f));
                                        if (step == 1) ImGui::CloseCurrentPopup();
                                        ImGui::EndPopup();
                                    }
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                            };

                            // 2a. Auto: 604px wide popup from button x=545..645 in 830px viewport -> slides to 830 - pad - 604 on Frame 1!
                            float f1Auto = 0.0f, f2Auto = 0.0f;
                            testSlideCase("##7zzc_slide_auto", 545.0f, 100.0f, 604.0f, ImGuiPopupAlign_Auto, true, f1Auto, f2Auto);
                            const float expectedSlideX = 830.0f - pad - 604.0f;
                            IMGEE_TEST_CHECK(std::fabs(f1Auto - expectedSlideX) < 1.5f);
                            IMGEE_TEST_CHECK(std::fabs(f2Auto - expectedSlideX) < 1.5f);

                            // 2b. Left with clamp_to_viewport = true also slides; clamp_to_viewport = false stays at 545:
                            float f1LeftC = 0.0f, f2LeftC = 0.0f;
                            testSlideCase("##7zzc_slide_left_c", 545.0f, 100.0f, 604.0f, ImGuiPopupAlign_Left, true, f1LeftC, f2LeftC);
                            IMGEE_TEST_CHECK(std::fabs(f1LeftC - expectedSlideX) < 1.5f);

                            float f1LeftU = 0.0f, f2LeftU = 0.0f;
                            testSlideCase("##7zzc_slide_left_u", 545.0f, 100.0f, 604.0f, ImGuiPopupAlign_Left, false, f1LeftU, f2LeftU);
                            IMGEE_TEST_CHECK(std::fabs(f1LeftU - 545.0f) < 1.5f);

                            // 2c. Right: 300px popup from button x=20..120 -> overflows left, clamps cleanly to pad:
                            float f1Right = 0.0f, f2Right = 0.0f;
                            testSlideCase("##7zzc_slide_right", 20.0f, 100.0f, 300.0f, ImGuiPopupAlign_Right, true, f1Right, f2Right);
                            IMGEE_TEST_CHECK(std::fabs(f1Right - pad) < 1.5f);
                            IMGEE_TEST_CHECK(std::fabs(f2Right - pad) < 1.5f);

                            // 2d. Center: 300px popup from button x=700..780 -> clamps cleanly to 830 - pad - 300:
                            float f1Center = 0.0f, f2Center = 0.0f;
                            testSlideCase("##7zzc_slide_center", 700.0f, 80.0f, 300.0f, ImGuiPopupAlign_Center, true, f1Center, f2Center);
                            IMGEE_TEST_CHECK(std::fabs(f1Center - (830.0f - pad - 300.0f)) < 1.5f);
                            IMGEE_TEST_CHECK(std::fabs(f2Center - (830.0f - pad - 300.0f)) < 1.5f);

                            io.DisplaySize = savedDisp;
                        }

                        // 3. Proportional Compact Checkboxes (CheckboxLink & MouseWheelCheckbox):
                        //    default 0.85f scale, empty ##id width, click toggle, compact only_over_box hit-test,
                        //    Hand cursor inside scrollable child, and scale = 1.0f stock fallback:
                        {
                            IMGEE_TEST_CHECK(std::fabs(ImGui::GetDefaultCheckboxScale() - 0.85f) < 0.001f);

                            bool vEmpty = false, vClick = false, vWheel = false, vScroll = false, vStock = false;
                            float emptyW = 0.0f, emptyH = 0.0f, frameH = 0.0f, stockW = 0.0f;
                            ImVec2 clickCenter(0, 0), wheelBoxPt(0, 0), wheelLabelPt(0, 0), scrollChkPt(0, 0);
                            ImGuiMouseCursor wheelBoxCur = ImGuiMouseCursor_Arrow;
                            ImGuiMouseCursor wheelLblCur = ImGuiMouseCursor_Arrow;
                            ImGuiMouseCursor scrollChkCur = ImGuiMouseCursor_Arrow;

                            auto run7zzcCheckboxFrame = [&](const ImVec2& mPos, bool down, float wheelY, float scaleOverride = 0.85f) {
                                ImGui::SetDefaultCheckboxScale(scaleOverride);
                                ImGui::ClearWheelGestureLock();
                                set7zzcInput(mPos, down, wheelY);
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(30.0f, 30.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(380.0f, 240.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowFocus();
                                ImGui::Begin("V172PropCheckboxWin", nullptr,
                                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
                                frameH = ImGui::GetFrameHeight();

                                // Empty-label table-cell checkbox
                                (void)ImGui::CheckboxLink("##7zzc_empty", &vEmpty);
                                {
                                    const ImVec2 mn = ImGui::GetItemRectMin();
                                    const ImVec2 mx = ImGui::GetItemRectMax();
                                    if (scaleOverride < 1.0f) {
                                        emptyW = mx.x - mn.x;
                                        emptyH = mx.y - mn.y;
                                    } else {
                                        stockW = mx.x - mn.x;
                                    }
                                }

                                // Labeled CheckboxLink
                                (void)ImGui::CheckboxLink("Click Toggle##7zzc_cl", &vClick);
                                {
                                    const ImVec2 mn = ImGui::GetItemRectMin();
                                    const ImVec2 mx = ImGui::GetItemRectMax();
                                    clickCenter = ImVec2((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f);
                                }

                                // Labeled MouseWheelCheckbox (non-scrollable parent)
                                const ImGuiMouseCursor prevCur = ImGui::GetMouseCursor();
                                (void)ImGui::MouseWheelCheckbox("Wheel Label Target##7zzc_mw", &vWheel);
                                {
                                    const ImVec2 mn = ImGui::GetItemRectMin();
                                    const ImVec2 mx = ImGui::GetItemRectMax();
                                    const float midY = (mn.y + mx.y) * 0.5f;
                                    wheelBoxPt   = ImVec2(mn.x + emptyW * 0.5f, midY);
                                    wheelLabelPt = ImVec2(mx.x - 16.0f, midY);
                                    if (std::fabs(mPos.x - wheelBoxPt.x) < 1.0f && std::fabs(mPos.y - wheelBoxPt.y) < 1.0f) {
                                        wheelBoxCur = ImGui::GetMouseCursor();
                                    }
                                    if (std::fabs(mPos.x - wheelLabelPt.x) < 1.0f && std::fabs(mPos.y - wheelLabelPt.y) < 1.0f) {
                                        wheelLblCur = ImGui::GetMouseCursor();
                                    }
                                }
                                (void)prevCur;

                                // Scrollable child with MouseWheelCheckbox -> must set Hand cursor (Zero-Inert Law!)
                                ImGui::BeginChild("##7zzc_scroll_child", ImVec2(240.0f, 52.0f));
                                (void)ImGui::MouseWheelCheckbox("Inside Scrollable##7zzc_sc", &vScroll);
                                {
                                    const ImVec2 mn = ImGui::GetItemRectMin();
                                    const ImVec2 mx = ImGui::GetItemRectMax();
                                    scrollChkPt = ImVec2(mn.x + 6.0f, (mn.y + mx.y) * 0.5f);
                                    if (std::fabs(mPos.x - scrollChkPt.x) < 1.0f && std::fabs(mPos.y - scrollChkPt.y) < 1.0f) {
                                        scrollChkCur = ImGui::GetMouseCursor();
                                    }
                                }
                                for (int k = 0; k < 10; ++k) {
                                    ImGui::Text("Filler line %d", k);
                                }
                                ImGui::EndChild();

                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            };

                            run7zzcCheckboxFrame(ImVec2(4.0f, 4.0f), false, 0.0f, 0.85f);
                            // Compact box is smaller than stock GetFrameHeight() while preserving row_h alignment
                            IMGEE_TEST_CHECK(emptyW >= 10.0f && emptyW < frameH);
                            IMGEE_TEST_CHECK(std::fabs(emptyH - frameH) < 0.01f);

                            // Click toggle on CheckboxLink
                            run7zzcCheckboxFrame(clickCenter, false, 0.0f, 0.85f);
                            run7zzcCheckboxFrame(clickCenter, true,  0.0f, 0.85f);
                            run7zzcCheckboxFrame(clickCenter, false, 0.0f, 0.85f);
                            IMGEE_TEST_CHECK(vClick == true);
                            run7zzcCheckboxFrame(clickCenter, true,  0.0f, 0.85f);
                            run7zzcCheckboxFrame(clickCenter, false, 0.0f, 0.85f);
                            IMGEE_TEST_CHECK(vClick == false);

                            // Compact only_over_box wheel hit-test: box wheels ON/OFF; label shows Hand and ignores wheel
                            run7zzcCheckboxFrame(wheelBoxPt, false, 0.0f, 0.85f);
                            IMGEE_TEST_CHECK(wheelBoxCur == IMGUI_EXTRA_WHEEL_CYCLE_DEFAULT_CURSOR);
                            run7zzcCheckboxFrame(wheelBoxPt, false, +1.0f, 0.85f);
                            IMGEE_TEST_CHECK(vWheel == true);
                            run7zzcCheckboxFrame(wheelBoxPt, false, -1.0f, 0.85f);
                            IMGEE_TEST_CHECK(vWheel == false);

                            run7zzcCheckboxFrame(wheelLabelPt, false, 0.0f, 0.85f);
                            IMGEE_TEST_CHECK(wheelLblCur == ImGuiMouseCursor_Hand);
                            run7zzcCheckboxFrame(wheelLabelPt, false, +1.0f, 0.85f);
                            IMGEE_TEST_CHECK(vWheel == false);

                            // Scrollable child: Hand cursor set (Zero-Inert Law!) and wheel passes through without toggling
                            run7zzcCheckboxFrame(scrollChkPt, false, 0.0f, 0.85f);
                            IMGEE_TEST_CHECK(scrollChkCur == ImGuiMouseCursor_Hand);
                            run7zzcCheckboxFrame(scrollChkPt, false, +1.0f, 0.85f);
                            IMGEE_TEST_CHECK(vScroll == false);

                            // Scale = 1.0f falls back to stock ImGui::Checkbox() (full GetFrameHeight() box)
                            run7zzcCheckboxFrame(ImVec2(4.0f, 4.0f), false, 0.0f, 1.0f);
                            IMGEE_TEST_CHECK(std::fabs(stockW - frameH) < 0.01f);
                            (void)vStock;

                            ImGui::SetDefaultCheckboxScale(0.85f);
                        }

                        set7zzcInput(ImVec2(-FLT_MAX, -FLT_MAX), false, 0.0f);
                    }

                    // 7zzd. v1.7.2 Adaptive TimedTooltip Wrap-Width Expansion for Unbreakable Tokens
                    //       & 12% Single-Line Orphan Prevention (TextMDProxy & TextProxy):
                    {
                        const ImVec2 savedDisp = io.DisplaySize;
                        io.DisplaySize = ImVec2(1280.0f, 720.0f);

                        ImGui::TimedTooltip::TooltipConfig cfg7zzd;
                        cfg7zzd.hover_delay_cycles         = 6;
                        cfg7zzd.max_display_cycles         = 200;
                        cfg7zzd.grace_period_cycles        = 0;
                        cfg7zzd.default_wrap_width         = 360.0f;
                        cfg7zzd.max_wrap_width             = 600.0f;
                        cfg7zzd.suppress_after_interaction = false;
                        ImGui::TimedTooltip::SetDefaultTooltipConfig(&cfg7zzd);
                        ImGui::TimedTooltip::ClearActiveTooltip();

                        // Pin explicit typography roles for deterministic 16px body/mono metrics
                        // (prior sections end with ClearFontRoles(), where legacy slot 5 maps to wideBold24):
                        ImGui::SetFontRole(ImGui::ImFontRole::Regular,   atlasFonts.regular16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Bold,      atlasFonts.bold16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Monospace, atlasFonts.regular16);

                        // Measure single-line height and build font-metric-exact test strings dynamically
                        float singleLineH = 14.0f;
                        std::string pathTok = "Scripts/SGES/Simple_Ground_Equipment_and_Services.lua";
                        std::string ultraTok = "Scripts/UltraLongPath/Segment_One/Segment_Two/Segment_Three/Very_Long_Unbreakable_Script_Name.lua";
                        std::string orphanProse = "Click here to inspect this setting";
                        std::string longProse;
                        {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::Begin("##V172WrapProbe");
                            singleLineH = ImGui::GetTextLineHeight();
                            while (ImGui::CalcTextSize(pathTok.c_str()).x < 410.0f) {
                                pathTok.insert(pathTok.size() - 4, "_Ext");
                            }
                            IMGEE_TEST_CHECK(ImGui::CalcTextSize(pathTok.c_str()).x > 405.0f &&
                                             ImGui::CalcTextSize(pathTok.c_str()).x < 560.0f);
                            while (ImGui::CalcTextSize(ultraTok.c_str()).x < 680.0f) {
                                ultraTok.insert(ultraTok.size() - 4, "_MoreSegment");
                            }
                            IMGEE_TEST_CHECK(ImGui::CalcTextSize(ultraTok.c_str()).x > 660.0f);
                            while (ImGui::CalcTextSize(orphanProse.c_str()).x < 376.0f) {
                                orphanProse += " tip";
                            }
                            IMGEE_TEST_CHECK(ImGui::CalcTextSize(orphanProse.c_str()).x > 372.0f &&
                                             ImGui::CalcTextSize(orphanProse.c_str()).x < 400.0f);
                            longProse = orphanProse + " and see more detail across multiple normal prose sentences that wrap cleanly.";
                            IMGEE_TEST_CHECK(ImGui::CalcTextSize(longProse.c_str()).x > 520.0f);
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }

                        auto runTooltipMeasureAndDisplay = [&](const char* winId,
                                                               bool isMd,
                                                               const std::string& tipText,
                                                               ImGuiID& outId) {
                            outId = 0;
                            ImGui::TimedTooltip::ClearActiveTooltip();
                            // Hover for 8 frames so Frame 1 measures, Frame 6 displays, and Frame 7-8 render Frame 2+:
                            for (int f = 0; f < 8; ++f) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                                io.AddMousePosEvent(100.0f, 100.0f);
#else
                                io.MousePos = ImVec2(100.0f, 100.0f);
#endif
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(240.0f, 120.0f), ImGuiCond_Always);
                                ImGui::Begin(winId, nullptr, ImGuiWindowFlags_NoSavedSettings);
                                ImGui::TextUnformatted("Hover Target");
                                outId = ImGui::GetID(winId);
                                if (isMd) {
                                    ImGui::TimedTooltip::TextMDProxy(outId, true, "%s", tipText.c_str());
                                } else {
                                    ImGui::TimedTooltip::TextProxy(outId, true, "%s", tipText.c_str());
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }
                        };

                        const float maxSingleLineWindowH = singleLineH * 1.65f + cfg7zzd.padding.y * 2.0f + 8.0f;

                        // 1. Markdown tooltip with unbreakable monospace path (~420px): expands > 360px, stays 1 line on Frame 1 & Frame 2+
                        {
                            ImGuiID idMdPath = 0;
                            const std::string mdPath = "`" + pathTok + "`";
                            runTooltipMeasureAndDisplay("V172MdPath", true, mdPath, idMdPath);
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(idMdPath);
                            IMGEE_TEST_CHECK(st.is_displayed);
                            IMGEE_TEST_CHECK(st.cached_wrap_width > 360.0f && st.cached_wrap_width <= 600.0f);
                            IMGEE_TEST_CHECK(st.perfect_size.x > 360.0f && st.perfect_size.x <= 604.0f);
                            IMGEE_TEST_CHECK(st.perfect_size.y < singleLineH * 1.65f + 6.0f);
                            IMGEE_TEST_CHECK(st.last_size.x > 360.0f);
                            IMGEE_TEST_CHECK(st.last_size.y < maxSingleLineWindowH);
                        }

                        // 1b. Markdown tooltip with multi-line prose + unbreakable path (Pass 2 expanded width):
                        {
                            ImGuiID idMdMix = 0;
                            const std::string mdMix = "Reloads script file:\n\n`" + pathTok + "`\n\n" + longProse;
                            runTooltipMeasureAndDisplay("V172MdMix", true, mdMix, idMdMix);
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(idMdMix);
                            IMGEE_TEST_CHECK(st.is_displayed);
                            IMGEE_TEST_CHECK(st.cached_wrap_width > 360.0f && st.cached_wrap_width <= 600.0f);
                            IMGEE_TEST_CHECK(st.perfect_size.x > 360.0f && st.perfect_size.x <= 608.0f);
                        }

                        // 1c. Wider ImFontRole::Monospace (16px) over compact Regular (12px) with default MarkdownConfig == nullptr:
                        //     Proves TextMDProxyV resolves ImFontRole::Monospace before token measurement so inline code
                        //     paths that fit in Regular (< 360px) yet exceed 360px in Monospace still expand cleanly!
                        {
                            ImGui::SetFontRole(ImGui::ImFontRole::Regular,   atlasFonts.compact12);
                            ImGui::SetFontRole(ImGui::ImFontRole::Monospace, atlasFonts.regular16);
                            ImGuiID idMdWideMono = 0;
                            const std::string mdWideMono = "`" + pathTok + "`";
                            runTooltipMeasureAndDisplay("V172MdWideMono", true, mdWideMono, idMdWideMono);
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(idMdWideMono);
                            IMGEE_TEST_CHECK(st.is_displayed);
                            IMGEE_TEST_CHECK(st.cached_wrap_width > 360.0f && st.cached_wrap_width <= 600.0f);
                            IMGEE_TEST_CHECK(st.perfect_size.x > 360.0f && st.perfect_size.x <= 604.0f);
                            IMGEE_TEST_CHECK(st.perfect_size.y < singleLineH * 1.65f + 6.0f);
                            IMGEE_TEST_CHECK(st.last_size.y < maxSingleLineWindowH);
                            ImGui::SetFontRole(ImGui::ImFontRole::Regular,   atlasFonts.regular16);
                            ImGui::SetFontRole(ImGui::ImFontRole::Monospace, atlasFonts.regular16);
                        }

                        // 2. Ultra-long unbreakable token (> 600px): clamps cleanly to max_wrap_width (600px) and wraps
                        {
                            ImGuiID idMdUltra = 0;
                            const std::string mdUltra = "`" + ultraTok + "`";
                            runTooltipMeasureAndDisplay("V172MdUltra", true, mdUltra, idMdUltra);
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(idMdUltra);
                            IMGEE_TEST_CHECK(st.is_displayed);
                            IMGEE_TEST_CHECK(st.cached_wrap_width <= 600.5f);
                            IMGEE_TEST_CHECK(st.perfect_size.x <= 608.0f);
                            IMGEE_TEST_CHECK(st.perfect_size.y > singleLineH * 1.5f);
                        }

                        // 3a. Short Markdown prose (~385px, <= 360 * 1.12): stays 1 line (no orphan wrap)
                        {
                            ImGuiID idMdOrphan = 0;
                            runTooltipMeasureAndDisplay("V172MdOrphan", true, orphanProse, idMdOrphan);
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(idMdOrphan);
                            IMGEE_TEST_CHECK(st.is_displayed);
                            IMGEE_TEST_CHECK(st.perfect_size.x > 360.0f && st.perfect_size.x <= 410.0f);
                            IMGEE_TEST_CHECK(st.perfect_size.y < singleLineH * 1.65f + 6.0f);
                            IMGEE_TEST_CHECK(st.last_size.y < maxSingleLineWindowH);
                        }

                        // 3b. Long multi-sentence Markdown prose (> 520px): wraps tightly at 360px
                        {
                            ImGuiID idMdLong = 0;
                            runTooltipMeasureAndDisplay("V172MdLongProse", true, longProse, idMdLong);
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(idMdLong);
                            IMGEE_TEST_CHECK(st.is_displayed);
                            IMGEE_TEST_CHECK(st.cached_wrap_width <= 360.5f);
                            IMGEE_TEST_CHECK(st.perfect_size.x <= 368.0f);
                            IMGEE_TEST_CHECK(st.perfect_size.y > singleLineH * 1.5f);
                        }

                        // 4. Plain TimedTooltip::TextProxy parity (unbreakable token, ultra-long clamp, 12% orphan, long prose):
                        {
                            ImGuiID idTxtPath = 0, idTxtUltra = 0, idTxtOrphan = 0, idTxtLong = 0;

                            runTooltipMeasureAndDisplay("V172TxtPath", false, pathTok, idTxtPath);
                            const auto& stPath = ImGui::TimedTooltip::GetTooltipStateMap().at(idTxtPath);
                            IMGEE_TEST_CHECK(stPath.is_displayed);
                            IMGEE_TEST_CHECK(stPath.cached_wrap_width > 360.0f && stPath.cached_wrap_width <= 600.0f);
                            IMGEE_TEST_CHECK(stPath.perfect_size.x > 360.0f && stPath.perfect_size.x <= 600.0f);
                            IMGEE_TEST_CHECK(stPath.perfect_size.y < singleLineH * 1.65f);
                            IMGEE_TEST_CHECK(stPath.last_size.y < maxSingleLineWindowH);

                            runTooltipMeasureAndDisplay("V172TxtUltra", false, ultraTok, idTxtUltra);
                            const auto& stUltra = ImGui::TimedTooltip::GetTooltipStateMap().at(idTxtUltra);
                            IMGEE_TEST_CHECK(stUltra.is_displayed);
                            IMGEE_TEST_CHECK(stUltra.cached_wrap_width <= 600.5f);
                            IMGEE_TEST_CHECK(stUltra.perfect_size.x <= 601.0f);
                            IMGEE_TEST_CHECK(stUltra.perfect_size.y > singleLineH * 1.5f);

                            runTooltipMeasureAndDisplay("V172TxtOrphan", false, orphanProse, idTxtOrphan);
                            const auto& stOrph = ImGui::TimedTooltip::GetTooltipStateMap().at(idTxtOrphan);
                            IMGEE_TEST_CHECK(stOrph.is_displayed);
                            IMGEE_TEST_CHECK(stOrph.perfect_size.x > 360.0f && stOrph.perfect_size.x <= 405.0f);
                            IMGEE_TEST_CHECK(stOrph.perfect_size.y < singleLineH * 1.65f);
                            IMGEE_TEST_CHECK(stOrph.last_size.y < maxSingleLineWindowH);

                            runTooltipMeasureAndDisplay("V172TxtLong", false, longProse, idTxtLong);
                            const auto& stLong = ImGui::TimedTooltip::GetTooltipStateMap().at(idTxtLong);
                            IMGEE_TEST_CHECK(stLong.is_displayed);
                            IMGEE_TEST_CHECK(stLong.cached_wrap_width <= 360.5f);
                            IMGEE_TEST_CHECK(stLong.perfect_size.x <= 362.0f);
                            IMGEE_TEST_CHECK(stLong.perfect_size.y > singleLineH * 1.5f);
                        }

                        ImGui::ClearFontRoles();
                        ImGui::TimedTooltip::SetDefaultTooltipConfig(nullptr);
                        ImGui::TimedTooltip::ClearActiveTooltip();
                        io.DisplaySize = savedDisp;
                    }

                    // 7zze. v1.7.2 GFM Table Auto-Width, Inner-vs-Outer Column Math,
                    //       Nested-Bold Visual Width & Premature Orphan Wrapping Fix:
                    {
                        const ImVec2 savedDisp7zze = io.DisplaySize;
                        const ImGuiStyle savedStyle7zze = ImGui::GetStyle();
                        io.DisplaySize = ImVec2(1280.0f, 720.0f);

                        ImGui::SetFontRole(ImGui::ImFontRole::Regular,   atlasFonts.regular16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Bold,      atlasFonts.bold16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Monospace, atlasFonts.regular16);

                        // 1. Recursive bold visual width parity in CalcInlineSpanVisualWidth():
                        //    <b><color=...>text</color></b> and **<color=...>text</color>** must strip
                        //    nested markup and match <b>text</b> / <color=...><b>text</b></color> exactly!
                        {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::Begin("##V172TableBoldWidthProbe", nullptr, ImGuiWindowFlags_NoSavedSettings);

                            ImGui::MarkdownConfig boldProbeCfg;
                            boldProbeCfg.regularFont = atlasFonts.regular16;
                            boldProbeCfg.boldFont    = atlasFonts.wideBold24; // Distinct 24px size proves boldFont is used

                            auto measureCellStr = [&](const char* s) -> float {
                                ImGui::TableCell c;
                                c.start = s;
                                c.end   = s + std::strlen(s);
                                return ImGui::TableDetail::CalcCellVisualWidth(c, false, boldProbeCfg);
                            };

                            const float wRegular      = measureCellStr("Wind direction toggle");
                            const float wPlainBold    = measureCellStr("<b>Wind direction toggle</b>");
                            const float wColorOutside = measureCellStr("<color=#ffd27d><b>Wind direction toggle</b></color>");
                            const float wColorInside  = measureCellStr("<b><color=#ffd27d>Wind direction toggle</color></b>");
                            const float wStrongInside = measureCellStr("<strong><color=#ffd27d>Wind direction toggle</color></strong>");
                            const float wMdBoldInside = measureCellStr("**<color=#ffd27d>Wind direction toggle</color>**");

                            IMGEE_TEST_CHECK(wPlainBold > wRegular * 1.25f);
                            IMGEE_TEST_CHECK(std::fabs(wColorOutside - wPlainBold) < 0.01f);
                            IMGEE_TEST_CHECK(std::fabs(wColorInside  - wPlainBold) < 0.01f);
                            IMGEE_TEST_CHECK(std::fabs(wStrongInside - wPlainBold) < 0.01f);
                            IMGEE_TEST_CHECK(std::fabs(wMdBoldInside - wPlainBold) < 0.01f);

                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }

                        // 2. 2-column tooltip table at scale = 0.92f with styled bold cells
                        //    (<color=...><b>...</b></color> and <b><color=...>...</color></b>) and wide CellPadding.x:
                        //    Neither column may wrap prematurely, and Col 0 must NOT receive double CellPadding.x * 2!
                        {
                            const std::string tipTableMd =
                                "| Key | Action |\n"
                                "| :--- | :--- |\n"
                                "| <key>Shift</key>+<key>W</key> | <color=#ffd27d><b>Wind direction toggle</b></color> |\n"
                                "| <key>Ctrl</key>+<key>D</key> | <b><color=#9ad0ff>Toggle Modern UI Demo window</color></b> |\n";

                            ImGui::GetStyle().CellPadding = ImVec2(10.0f, 3.0f);
                            const float cellPadX = ImGui::GetStyle().CellPadding.x;

                            float tipCol0Given = 0.0f;
                            float tipCol1Given = 0.0f;
                            float tipTableH    = 0.0f;
                            float expectedCol0Inner = 0.0f;
                            float expectedCol1TextW = 0.0f;
                            float scaledLineH       = 0.0f;
                            int   tipTableIdx       = -1;

                            for (int f = 0; f < 2; ++f) {
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(640.0f, 320.0f), ImGuiCond_Always);
                                ImGui::Begin("##V172TipTableWin", nullptr,
                                             ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings);
                                ImGui::ImGeeCompat::SetWindowFontScale(0.92f);
                                const float sc = ImGui::GetVisualScale();
                                scaledLineH = ImGui::GetTextLineHeight();

                                ImGui::MarkdownConfig tipMdCfg;
                                tipMdCfg.regularFont = atlasFonts.regular16;
                                tipMdCfg.boldFont    = atlasFonts.bold16;
                                tipMdCfg.wrapWidth   = 560.0f;

                                ImGui::TableCell c0a, c0b, c1b;
                                const char* s0a = "<key>Shift</key>+<key>W</key>";
                                const char* s0b = "<key>Ctrl</key>+<key>D</key>";
                                const char* s1b = "<b><color=#9ad0ff>Toggle Modern UI Demo window</color></b>";
                                c0a.start = s0a; c0a.end = s0a + std::strlen(s0a);
                                c0b.start = s0b; c0b.end = s0b + std::strlen(s0b);
                                c1b.start = s1b; c1b.end = s1b + std::strlen(s1b);
                                const float rawCol0W = (std::max)(ImGui::TableDetail::CalcCellVisualWidth(c0a, false, tipMdCfg),
                                                                  ImGui::TableDetail::CalcCellVisualWidth(c0b, false, tipMdCfg));
                                expectedCol0Inner = std::ceil((std::max)(rawCol0W + 8.0f * sc, 24.0f * sc));
                                expectedCol1TextW = ImGui::TableDetail::CalcCellVisualWidth(c1b, false, tipMdCfg);

                                const int tablesBefore = ImGui::GetCurrentContext()->Tables.GetBufSize();
                                ImGui::MD::TextWrapped(tipTableMd, &tipMdCfg);
                                const int tablesAfter = ImGui::GetCurrentContext()->Tables.GetBufSize();
                                if (tablesAfter > tablesBefore) {
                                    tipTableIdx = tablesAfter - 1;
                                }
                                if (tipTableIdx >= 0) {
                                    ImGuiTable* tbl = ImGui::GetCurrentContext()->Tables.GetByIndex(tipTableIdx);
                                    if (tbl && tbl->ColumnsCount == 2) {
                                        tipCol0Given = tbl->Columns[0].WidthGiven;
                                        tipCol1Given = tbl->Columns[1].WidthGiven;
                                        tipTableH    = tbl->OuterRect.GetHeight();
                                    }
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }

                            // Col 0 gets exact inner width (NOT inflated by double CellPadding.x * 2 = +20px!):
                            IMGEE_TEST_CHECK(tipCol0Given >= expectedCol0Inner - 1.5f);
                            IMGEE_TEST_CHECK(tipCol0Given <= expectedCol0Inner + 2.5f);
                            IMGEE_TEST_CHECK(tipCol0Given < expectedCol0Inner + cellPadX * 1.5f);
                            // Col 1 gets its full inner width (zero pixels stolen by Col 0):
                            IMGEE_TEST_CHECK(tipCol1Given >= expectedCol1TextW + 2.0f);
                            // Total height for 1 header + 2 single-line body rows (no premature orphan line wrap!):
                            const float singleRowBudget = ImGui::GetStyle().CellPadding.y * 2.0f + scaledLineH + 6.0f;
                            IMGEE_TEST_CHECK(tipTableH > scaledLineH * 2.5f && tipTableH < singleRowBudget * 3.0f + scaledLineH * 0.75f);
                        }

                        // 3. Regular (non-tooltip) 2-column Markdown table with one narrow + one wide column
                        //    and generous CellPadding.x = 12px: WidthStretch must use pure inner widths so narrow
                        //    Col 0 does not steal pixels from wide Col 1 or trigger single-word orphan wrapping!
                        {
                            const std::string regTableMd =
                                "| ID | Action Description |\n"
                                "| :--- | :--- |\n"
                                "| 1 | Wind direction toggle |\n"
                                "| 2 | Toggle FlyWithLua Modern UI Demo window |\n";

                            ImGui::GetStyle().CellPadding = ImVec2(12.0f, 3.0f);

                            float regCol0Given = 0.0f;
                            float regCol1Given = 0.0f;
                            float regTableH    = 0.0f;
                            float regCol1TextW = 0.0f;
                            float regLineH     = 0.0f;
                            int   regTableIdx  = -1;

                            for (int f = 0; f < 2; ++f) {
                                io.DeltaTime = 1.0f / 60.0f;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(760.0f, 320.0f), ImGuiCond_Always);
                                ImGui::Begin("##V172RegTableWin", nullptr, ImGuiWindowFlags_NoSavedSettings);
                                regLineH = ImGui::GetTextLineHeight();

                                ImGui::MarkdownConfig regMdCfg;
                                regMdCfg.regularFont = atlasFonts.regular16;
                                regMdCfg.boldFont    = atlasFonts.bold16;

                                ImGui::TableCell c1;
                                const char* s1 = "Toggle FlyWithLua Modern UI Demo window";
                                c1.start = s1; c1.end = s1 + std::strlen(s1);
                                regCol1TextW = ImGui::TableDetail::CalcCellVisualWidth(c1, false, regMdCfg);

                                const int tablesBefore = ImGui::GetCurrentContext()->Tables.GetBufSize();
                                ImGui::MD::TextWrapped(regTableMd, &regMdCfg);
                                const int tablesAfter = ImGui::GetCurrentContext()->Tables.GetBufSize();
                                if (tablesAfter > tablesBefore) {
                                    regTableIdx = tablesAfter - 1;
                                }
                                if (regTableIdx >= 0) {
                                    ImGuiTable* tbl = ImGui::GetCurrentContext()->Tables.GetByIndex(regTableIdx);
                                    if (tbl && tbl->ColumnsCount == 2) {
                                        regCol0Given = tbl->Columns[0].WidthGiven;
                                        regCol1Given = tbl->Columns[1].WidthGiven;
                                        regTableH    = tbl->OuterRect.GetHeight();
                                    }
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }

                            // Wide Col 1 receives full inner width + breathing room (never starved by narrow Col 0's padding):
                            IMGEE_TEST_CHECK(regCol0Given > 20.0f && regCol0Given < 90.0f);
                            IMGEE_TEST_CHECK(regCol1Given >= regCol1TextW + 8.0f);
                            // Total height stays strictly 3 single-line rows (1 header + 2 body rows, zero orphan wrap):
                            const float regRowBudget = ImGui::GetStyle().CellPadding.y * 2.0f + regLineH + 6.0f;
                            IMGEE_TEST_CHECK(regTableH > regLineH * 2.5f && regTableH < regRowBudget * 3.0f + regLineH * 0.75f);
                        }

                        ImGui::ClearFontRoles();
                        ImGui::GetStyle() = savedStyle7zze;
                        io.DisplaySize = savedDisp7zze;
                    }

                    // 7zzf. v1.7.2 Eliminate 1-2 Frame First-Open Jump on Custom BeginStationaryTooltip Cards:
                    //       Frame 1 measures exact layout size via DC.CursorMaxPos offscreen; Frame 2 lands
                    //       immediately in the edge-clamped/flipped position with zero Frame 2 -> Frame 3 jump
                    //       (both brand-new and reused after clearing last_size = (0,0)), and tiny cards never stall offscreen.
                    {
                        const ImVec2 savedDisp7zzf = io.DisplaySize;
                        io.DisplaySize = ImVec2(1280.0f, 720.0f);

                        ImGui::TimedTooltip::TooltipConfig cfg7zzf;
                        cfg7zzf.hover_delay_cycles         = 6;
                        cfg7zzf.max_display_cycles         = 200;
                        cfg7zzf.grace_period_cycles        = 0;
                        cfg7zzf.suppress_after_interaction = false;
                        ImGui::TimedTooltip::SetDefaultTooltipConfig(&cfg7zzf);
                        ImGui::TimedTooltip::ClearActiveTooltip();

                        const ImVec2 brCursor(1200.0f, 670.0f); // Near bottom-right display edge (forces both X and Y flip)
                        ImGuiID cardId = 0;

                        auto runCustomCardFrame = [&](const ImVec2& cursorPos,
                                                      bool hovered,
                                                      float dummyW,
                                                      float dummyH,
                                                      bool& outOpened,
                                                      ImVec2& outWinPos,
                                                      ImVec2& outWinSize) {
                            outOpened  = false;
                            outWinPos  = ImVec2(0.0f, 0.0f);
                            outWinSize = ImVec2(0.0f, 0.0f);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                            io.AddMousePosEvent(cursorPos.x, cursorPos.y);
#else
                            io.MousePos = cursorPos;
#endif
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(980.0f, 580.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(260.0f, 120.0f), ImGuiCond_Always);
                            ImGui::Begin("##V172CustomCardHost", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            ImGui::TextUnformatted("Custom Card Target");
                            cardId = ImGui::GetID("##v172_custom_card_tip");
                            if (ImGui::TimedTooltip::BeginStationaryTooltipProxy(cardId, hovered, &cfg7zzf)) {
                                outOpened  = true;
                                outWinPos  = ImGui::GetWindowPos();
                                outWinSize = ImGui::GetWindowSize();
                                ImGui::Dummy(ImVec2(dummyW, dummyH));
                                ImGui::TimedTooltip::EndStationaryTooltip(cardId);
                            }
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        // 1. Brand-new custom BeginStationaryTooltipProxy near bottom-right display edge:
                        bool opened = false;
                        ImVec2 posF1(0, 0), szF1(0, 0), posF2(0, 0), szF2(0, 0), posF3(0, 0), szF3(0, 0);
                        for (int f = 0; f < 5; ++f) {
                            runCustomCardFrame(brCursor, true, 260.0f, 140.0f, opened, posF1, szF1);
                            IMGEE_TEST_CHECK(!opened);
                        }
                        // Frame 1 of open: offscreen measurement frame captures exact >= 260x140 layout size in last_size!
                        runCustomCardFrame(brCursor, true, 260.0f, 140.0f, opened, posF1, szF1);
                        IMGEE_TEST_CHECK(opened);
                        IMGEE_TEST_CHECK(posF1.x < -5000.0f && posF1.y < -5000.0f);
                        {
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(cardId);
                            IMGEE_TEST_CHECK(st.did_offscreen_measure == true);
                            IMGEE_TEST_CHECK(st.last_size.x >= 260.0f && st.last_size.y >= 140.0f);
                        }

                        // Frame 2 (first visible onscreen frame): lands immediately in flipped UP+LEFT spot!
                        runCustomCardFrame(brCursor, true, 260.0f, 140.0f, opened, posF2, szF2);
                        IMGEE_TEST_CHECK(opened);
                        IMGEE_TEST_CHECK(posF2.x >= 0.0f && posF2.y >= 0.0f);
                        IMGEE_TEST_CHECK(posF2.x + szF2.x <= brCursor.x + 1.0f);
                        IMGEE_TEST_CHECK(posF2.y + szF2.y <= brCursor.y + 1.0f);
                        IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap().at(cardId).did_offscreen_measure == false);

                        // Frame 3: zero Frame 2 -> Frame 3 position jump!
                        runCustomCardFrame(brCursor, true, 260.0f, 140.0f, opened, posF3, szF3);
                        IMGEE_TEST_CHECK(opened);
                        IMGEE_TEST_CHECK(std::fabs(posF3.x - posF2.x) < 0.5f);
                        IMGEE_TEST_CHECK(std::fabs(posF3.y - posF2.y) < 0.5f);

                        // 2. Reused tooltip after invalidating last_size = (0, 0) for larger dynamic card (320 x 200):
                        ImGui::TimedTooltip::GetTooltipStateMap().at(cardId).last_size = ImVec2(0.0f, 0.0f);
                        ImVec2 posA(0, 0), szA(0, 0), posB(0, 0), szB(0, 0), posC(0, 0), szC(0, 0);
                        // Frame A: one-shot offscreen measure ignores stale GetWindowSize() and captures new >= 320x200!
                        runCustomCardFrame(brCursor, true, 320.0f, 200.0f, opened, posA, szA);
                        IMGEE_TEST_CHECK(opened);
                        IMGEE_TEST_CHECK(posA.x < -5000.0f && posA.y < -5000.0f);
                        {
                            const auto& st = ImGui::TimedTooltip::GetTooltipStateMap().at(cardId);
                            IMGEE_TEST_CHECK(st.did_offscreen_measure == true);
                            IMGEE_TEST_CHECK(st.last_size.x >= 320.0f && st.last_size.y >= 200.0f);
                        }
                        // Frame B: immediately onscreen in new flipped position!
                        runCustomCardFrame(brCursor, true, 320.0f, 200.0f, opened, posB, szB);
                        IMGEE_TEST_CHECK(opened);
                        IMGEE_TEST_CHECK(posB.x >= 0.0f && posB.y >= 0.0f);
                        IMGEE_TEST_CHECK(posB.x + szB.x <= brCursor.x + 1.0f);
                        IMGEE_TEST_CHECK(posB.y + szB.y <= brCursor.y + 1.0f);
                        IMGEE_TEST_CHECK(posB.x < posF2.x - 40.0f && posB.y < posF2.y - 40.0f);
                        // Frame C: zero Frame B -> Frame C jump!
                        runCustomCardFrame(brCursor, true, 320.0f, 200.0f, opened, posC, szC);
                        IMGEE_TEST_CHECK(opened);
                        IMGEE_TEST_CHECK(std::fabs(posC.x - posB.x) < 0.5f);
                        IMGEE_TEST_CHECK(std::fabs(posC.y - posB.y) < 0.5f);

                        // 3. One-shot safety guard: tiny custom card (< 35x20) never gets stuck offscreen on Frame 2:
                        ImGui::TimedTooltip::ClearActiveTooltip();
                        ImGuiID tinyCardId = 0;
                        ImVec2 tinyPos1(0, 0), tinyPos2(0, 0);
                        auto runTinyCard = [&](bool hov, bool& outOp, ImVec2& outP) {
                            outOp = false;
                            outP  = ImVec2(0.0f, 0.0f);
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18900)
                            io.AddMousePosEvent(200.0f, 200.0f);
#else
                            io.MousePos = ImVec2(200.0f, 200.0f);
#endif
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(120.0f, 120.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(180.0f, 100.0f), ImGuiCond_Always);
                            ImGui::Begin("##V172TinyCardHost", nullptr, ImGuiWindowFlags_NoSavedSettings);
                            tinyCardId = ImGui::GetID("##v172_tiny_card_tip");
                            if (ImGui::TimedTooltip::BeginStationaryTooltipProxy(tinyCardId, hov, &cfg7zzf)) {
                                outOp = true;
                                outP  = ImGui::GetWindowPos();
                                ImGui::Dummy(ImVec2(4.0f, 4.0f));
                                ImGui::TimedTooltip::EndStationaryTooltip(tinyCardId);
                            }
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };
                        for (int f = 0; f < 5; ++f) runTinyCard(true, opened, tinyPos1);
                        runTinyCard(true, opened, tinyPos1);
                        IMGEE_TEST_CHECK(opened && tinyPos1.x < -5000.0f);
                        runTinyCard(true, opened, tinyPos2);
                        IMGEE_TEST_CHECK(opened && tinyPos2.x >= 0.0f && tinyPos2.y >= 0.0f);
                        // Unhovering resets did_offscreen_measure cleanly:
                        runTinyCard(false, opened, tinyPos2);
                        IMGEE_TEST_CHECK(!opened);
                        IMGEE_TEST_CHECK(ImGui::TimedTooltip::GetTooltipStateMap().at(tinyCardId).did_offscreen_measure == false);

                        ImGui::TimedTooltip::SetDefaultTooltipConfig(nullptr);
                        ImGui::TimedTooltip::ClearActiveTooltip();
                        io.DisplaySize = savedDisp7zzf;
                    }

                    // 7zzg. v1.7.2 Vertical Viewport Clamping, Auto-Flip & Auto-Scroll in BeginAnchoredPopup:
                    //       (a) Tall BelowItem popup overflowing DisplaySize.y with avail_above <= avail_below stays
                    //           flush below, clamps inside DisplaySize.y - pad_y, enables vertical scroll, and
                    //           preserves caller min_width constraint (matchTriggerWidth);
                    //       (b) Overflowing BelowItem popup with avail_above > avail_below flips cleanly to AboveItem
                    //           flush with item_min.y - anchor_gap_y and stays inside [pad_y, DisplaySize.y - pad_y];
                    //       (c) Growing DisplaySize.y recovers full unconstrained height (and un-flips back to BelowItem)
                    //           without getting trapped at the previously clamped height;
                    //       (d) Tiny-headroom fallback clamps into full viewport height when both sides are cramped;
                    //       (e) clamp_to_viewport = false leaves vertical height unconstrained.
                    {
                        const ImVec2 savedDisp7zzg = io.DisplaySize;
                        const float padY7zzg = (std::max)(4.0f, ImGui::GetStyle().DisplayWindowPadding.y);
                        const float gapY7zzg = ImGui::Detail::ResolvePopupAnchorGap(FLT_MAX, ImGui::GetStyle());

                        auto run7zzgPopupFrame = [&](const char* popId,
                                                     float dispH,
                                                     float btnY,
                                                     int itemCount,
                                                     bool openNow,
                                                     bool closeAfter,
                                                     bool clampFlag,
                                                     float minWidthConstraint,
                                                     ImVec2& outItemMin,
                                                     ImVec2& outItemMax,
                                                     bool& outOpened,
                                                     ImVec2& outPopPos,
                                                     ImVec2& outPopSize,
                                                     float& outScrollMaxY,
                                                     float& outLastContentH) {
                            io.DisplaySize = ImVec2(800.0f, dispH);
                            io.DeltaTime   = 1.0f / 60.0f;
                            outOpened       = false;
                            outPopPos       = ImVec2(0.0f, 0.0f);
                            outPopSize      = ImVec2(0.0f, 0.0f);
                            outScrollMaxY   = 0.0f;
                            outLastContentH = 0.0f;

                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(800.0f, dispH), ImGuiCond_Always);
                            ImGui::Begin("##V172VertPopupHost", nullptr,
                                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDecoration |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus);
                            ImGui::SetCursorScreenPos(ImVec2(40.0f, btnY));
                            (void)ImGui::Button("Cmds##7zzg_btn", ImVec2(110.0f, 22.0f));
                            outItemMin = ImGui::GetItemRectMin();
                            outItemMax = ImGui::GetItemRectMax();
                            if (openNow) {
                                IMGEE_TEST_CHECK(ImGui::OpenPopupAtItem(popId, ImGuiPopupAnchor_BelowItem, ImGuiPopupAlign_Left));
                            }
                            if (minWidthConstraint > 0.0f) {
                                ImGui::SetNextWindowSizeConstraints(ImVec2(minWidthConstraint, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
                            }
                            if (ImGui::BeginAnchoredPopup(popId, 0, true, clampFlag)) {
                                outOpened     = true;
                                outPopPos     = ImGui::GetWindowPos();
                                outPopSize    = ImGui::GetWindowSize();
                                outScrollMaxY = ImGui::GetScrollMaxY();
                                for (int idx = 0; idx < itemCount; ++idx) {
                                    char itemBuf[48];
                                    std::snprintf(itemBuf, sizeof(itemBuf), "Command Item %02d##7zzg_%d", idx + 1, idx);
                                    (void)ImGui::Selectable(itemBuf, idx == 0);
                                }
                                if (closeAfter) {
                                    ImGui::CloseCurrentPopup();
                                }
                                ImGui::EndPopup();
                            }
                            if (const ImGui::Detail::AnchoredPopupState* pst = ImGui::Detail::FindPopupState(ImGui::GetID(popId))) {
                                outLastContentH = pst->last_content_h;
                            }
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        // (a) Tall 14-item BelowItem popup in 220px viewport (btn at y=16..38 -> avail_above << avail_below):
                        {
                            const char* popA = "##7zzg_tall_below";
                            ImVec2 iMin(0, 0), iMax(0, 0), pPos(0, 0), pSz(0, 0);
                            bool op = false;
                            float sMaxY = 0.0f, lastNatH = 0.0f;

                            // Frame 0: open popup
                            run7zzgPopupFrame(popA, 220.0f, 16.0f, 14, true, false, true, 220.0f,
                                              iMin, iMax, op, pPos, pSz, sMaxY, lastNatH);
                            // Frame 1 (hidden measure) + Frame 2 (visible) + Frame 3 (steady)
                            for (int step = 0; step < 3; ++step) {
                                run7zzgPopupFrame(popA, 220.0f, 16.0f, 14, false, false, true, 220.0f,
                                                  iMin, iMax, op, pPos, pSz, sMaxY, lastNatH);
                                IMGEE_TEST_CHECK(op);
                                if (step >= 1) {
                                    const float expectedBelowY = iMax.y + gapY7zzg;
                                    IMGEE_TEST_CHECK(std::fabs(pPos.y - expectedBelowY) <= 1.5f);
                                    IMGEE_TEST_CHECK(pPos.y + pSz.y <= 220.0f - padY7zzg + 1.0f);
                                    IMGEE_TEST_CHECK(sMaxY > 0.0f);
                                    IMGEE_TEST_CHECK(pSz.x >= 220.0f - 0.5f);
                                    IMGEE_TEST_CHECK(lastNatH > pSz.y + 15.0f);
                                }
                            }
                            const float clampedH   = pSz.y;
                            const float measuredNat = lastNatH;

                            // (c-1) Expand viewport from 220px to 720px while still open: must un-clamp back to full height!
                            for (int step = 0; step < 2; ++step) {
                                run7zzgPopupFrame(popA, 720.0f, 16.0f, 14, false, step == 1, true, 220.0f,
                                                  iMin, iMax, op, pPos, pSz, sMaxY, lastNatH);
                                IMGEE_TEST_CHECK(op);
                            }
                            IMGEE_TEST_CHECK(pSz.y > clampedH + 20.0f);
                            IMGEE_TEST_CHECK(std::fabs(pSz.y - measuredNat) <= 6.0f);
                            IMGEE_TEST_CHECK(sMaxY <= 1.0f);
                            IMGEE_TEST_CHECK(pSz.x >= 220.0f - 0.5f);
                        }

                        // (b) & (c-2) Overflowing BelowItem popup where avail_above > avail_below flips cleanly to AboveItem,
                        //             then un-flips back to BelowItem when DisplaySize.y grows!
                        {
                            const char* popB = "##7zzg_auto_flip";
                            ImVec2 iMin(0, 0), iMax(0, 0), pPos(0, 0), pSz(0, 0);
                            bool op = false;
                            float sMaxY = 0.0f, lastNatH = 0.0f;

                            // Display height 460px, trigger at y=350..372 (avail_below ~ 80px, avail_above ~ 342px)
                            run7zzgPopupFrame(popB, 460.0f, 350.0f, 12, true, false, true, 0.0f,
                                              iMin, iMax, op, pPos, pSz, sMaxY, lastNatH);
                            for (int step = 0; step < 3; ++step) {
                                run7zzgPopupFrame(popB, 460.0f, 350.0f, 12, false, false, true, 0.0f,
                                                  iMin, iMax, op, pPos, pSz, sMaxY, lastNatH);
                                IMGEE_TEST_CHECK(op);
                                if (step >= 1) {
                                    // Flipped cleanly to AboveItem on Frame 2 (first visible frame) and Frame 3!
                                    const float expectedAboveY = iMin.y - gapY7zzg;
                                    IMGEE_TEST_CHECK(std::fabs((pPos.y + pSz.y) - expectedAboveY) <= 1.5f);
                                    IMGEE_TEST_CHECK(pPos.y >= padY7zzg - 1.0f);
                                    IMGEE_TEST_CHECK(pPos.y + pSz.y <= 460.0f - padY7zzg + 1.0f);
                                    IMGEE_TEST_CHECK(sMaxY <= 1.0f);
                                }
                            }

                            // Grow viewport to 800px: requested_anchor (BelowItem) now fits -> un-flips cleanly back below!
                            for (int step = 0; step < 2; ++step) {
                                run7zzgPopupFrame(popB, 800.0f, 350.0f, 12, false, step == 1, true, 0.0f,
                                                  iMin, iMax, op, pPos, pSz, sMaxY, lastNatH);
                                IMGEE_TEST_CHECK(op);
                            }
                            const float expectedBelowY = iMax.y + gapY7zzg;
                            IMGEE_TEST_CHECK(std::fabs(pPos.y - expectedBelowY) <= 1.5f);
                            IMGEE_TEST_CHECK(sMaxY <= 1.0f);
                        }

                        // (d) Tiny-headroom fallback: both sides < min_usable_h -> uses full viewport height inside [pad_y, H - pad_y]:
                        {
                            const char* popD = "##7zzg_tiny_headroom";
                            ImVec2 iMin(0, 0), iMax(0, 0), pPos(0, 0), pSz(0, 0);
                            bool op = false;
                            float sMaxY = 0.0f, lastNatH = 0.0f;

                            // Display height 130px, trigger centered at y=54..76 (avail_above ~ 46px, avail_below ~ 46px)
                            run7zzgPopupFrame(popD, 130.0f, 54.0f, 12, true, false, true, 0.0f,
                                              iMin, iMax, op, pPos, pSz, sMaxY, lastNatH);
                            for (int step = 0; step < 3; ++step) {
                                run7zzgPopupFrame(popD, 130.0f, 54.0f, 12, false, step == 2, true, 0.0f,
                                                  iMin, iMax, op, pPos, pSz, sMaxY, lastNatH);
                                IMGEE_TEST_CHECK(op);
                                if (step >= 1) {
                                    IMGEE_TEST_CHECK(pPos.y >= padY7zzg - 1.0f);
                                    IMGEE_TEST_CHECK(pPos.y + pSz.y <= 130.0f - padY7zzg + 1.0f);
                                    IMGEE_TEST_CHECK(pSz.y > 70.0f); // Uses full viewport height, not crushed to 46px!
                                    IMGEE_TEST_CHECK(sMaxY > 0.0f);
                                }
                            }
                        }

                        // (e) clamp_to_viewport = false opt-out preserves legacy unconstrained vertical sizing:
                        {
                            const char* popE = "##7zzg_unclamped";
                            ImVec2 iMin(0, 0), iMax(0, 0), pPos(0, 0), pSz(0, 0);
                            bool op = false;
                            float sMaxY = 0.0f, lastNatH = 0.0f;

                            run7zzgPopupFrame(popE, 220.0f, 16.0f, 14, true, false, false, 0.0f,
                                              iMin, iMax, op, pPos, pSz, sMaxY, lastNatH);
                            for (int step = 0; step < 3; ++step) {
                                run7zzgPopupFrame(popE, 220.0f, 16.0f, 14, false, step == 2, false, 0.0f,
                                                  iMin, iMax, op, pPos, pSz, sMaxY, lastNatH);
                                IMGEE_TEST_CHECK(op);
                            }
                            // Unclamped BelowItem popup overflows 220px - padY7zzg (ImGui WorkSize clamps only to full display height)
                            IMGEE_TEST_CHECK(pPos.y + pSz.y > 220.0f - padY7zzg + 10.0f);
                        }

                        io.DisplaySize = savedDisp7zzg;
                    }

                    // 7zzh. v1.7.2 Size-Tag Scaling, Nested Capsule Measurement & Table Cell Width Delegation:
                    //       Verify <big><badge ... mono>...</badge></big> measures accurately across both
                    //       MeasureMarkdownLineWidth() and TableDetail::CalcCellVisualWidth(), matches actual
                    //       rendered badge width with zero right-edge clipping in a 2-column GFM table,
                    //       plain <big>/<huge>/<small>/<tiny> multipliers work on ImGui v1.92+, and bold cells
                    //       (<b><color=...>...</color></b>) + snake_case / C++ text remain exact.
                    {
                        const ImVec2 savedDisp7zzh   = io.DisplaySize;
                        const ImGuiStyle savedSty7zzh = ImGui::GetStyle();
                        io.DisplaySize = ImVec2(960.0f, 520.0f);

                        ImGui::ClearFontRoles();
                        ImGui::SetFontRole(ImGui::ImFontRole::Regular,   atlasFonts.regular16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Bold,      atlasFonts.bold16);
                        ImGui::SetFontRole(ImGui::ImFontRole::Title,     atlasFonts.wideBold24);
                        ImGui::SetFontRole(ImGui::ImFontRole::BoldLarge, atlasFonts.wideBold24);
                        ImGui::SetFontRole(ImGui::ImFontRole::Monospace, atlasFonts.wideBold24); // Clearly distinct wider mono font

                        ImGui::MarkdownConfig mdCfg7zzh;
                        mdCfg7zzh.regularFont = atlasFonts.regular16;
                        mdCfg7zzh.boldFont    = atlasFonts.bold16;
                        mdCfg7zzh.monoFont    = atlasFonts.wideBold24;

                        const char* sBigMonoBadge = "<big><badge bg=#273952 fg=#E6F1FF mono>lua/rudder_control/toggle</badge></big>";
                        const char* sMonoBadge    = "<badge bg=#273952 fg=#E6F1FF mono>lua/rudder_control/toggle</badge>";
                        const char* sBigPlainBadge = "<big><badge bg=#273952 fg=#E6F1FF>lua/rudder_control/toggle</badge></big>";
                        const char* sPlainBadge   = "<badge bg=#273952 fg=#E6F1FF>lua/rudder_control/toggle</badge>";
                        const char* sPlainText    = "lua/rudder_control/toggle";

                        float wLineBigMono = 0.0f, wCellBigMono = 0.0f, wLineMono = 0.0f;
                        float wLineBigPlain = 0.0f, wLinePlainBadge = 0.0f, wLinePlain = 0.0f;
                        float renderedBigMonoBadgeW = 0.0f;
                        float wHelloReg = 0.0f, wHelloBig = 0.0f, wHelloHuge = 0.0f, wHelloSmall = 0.0f, wHelloTiny = 0.0f;
                        float wBoldNested = 0.0f, wBoldPlain = 0.0f, wHeaderCell = 0.0f, wBodyCell = 0.0f;
                        float wCppText = 0.0f, wCppRaw = 0.0f;
                        float tblCol0Given = 0.0f;
                        int   tblIdx7zzh = -1;

                        const std::string badgeTableMd =
                            std::string("| Command | Action |\n") +
                            "| :--- | :--- |\n" +
                            "| " + sBigMonoBadge + " | <b><color=#ffd27d>Wind direction toggle</color></b> |\n";

                        for (int f = 0; f < 2; ++f) {
                            io.DeltaTime = 1.0f / 60.0f;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(900.0f, 440.0f), ImGuiCond_Always);
                            ImGui::Begin("##V172SizeBadgeTableWin", nullptr, ImGuiWindowFlags_NoSavedSettings);

                            auto measCell = [&](const char* s, bool isHdr, const ImGui::MarkdownConfig& c) -> float {
                                ImGui::TableCell tc;
                                tc.start = s;
                                tc.end   = s + std::strlen(s);
                                return ImGui::TableDetail::CalcCellVisualWidth(tc, isHdr, c);
                            };

                            wLineBigMono    = ImGui::MeasureMarkdownLineWidth(sBigMonoBadge, std::strlen(sBigMonoBadge), &mdCfg7zzh);
                            wCellBigMono    = measCell(sBigMonoBadge, false, mdCfg7zzh);
                            wLineMono       = ImGui::MeasureMarkdownLineWidth(sMonoBadge, std::strlen(sMonoBadge), &mdCfg7zzh);
                            wLineBigPlain   = ImGui::MeasureMarkdownLineWidth(sBigPlainBadge, std::strlen(sBigPlainBadge), &mdCfg7zzh);
                            wLinePlainBadge = ImGui::MeasureMarkdownLineWidth(sPlainBadge, std::strlen(sPlainBadge), &mdCfg7zzh);
                            wLinePlain      = ImGui::MeasureMarkdownLineWidth(sPlainText, std::strlen(sPlainText), &mdCfg7zzh);

                            // Measure actual rendered width of <big><badge ... mono>...</badge></big>
                            const float beforeX = ImGui::GetCursorScreenPos().x;
                            ImGui::MarkdownExt(sBigMonoBadge, std::strlen(sBigMonoBadge), &mdCfg7zzh, false);
                            renderedBigMonoBadgeW = ImGui::GetItemRectMax().x - beforeX;

                            // Plain size tags
                            wHelloReg   = ImGui::MeasureMarkdownLineWidth("Hello", 5, &mdCfg7zzh);
                            wHelloBig   = ImGui::MeasureMarkdownLineWidth("<big>Hello</big>", 16, &mdCfg7zzh);
                            wHelloHuge  = ImGui::MeasureMarkdownLineWidth("<huge>Hello</huge>", 18, &mdCfg7zzh);
                            wHelloSmall = ImGui::MeasureMarkdownLineWidth("<small>Hello</small>", 20, &mdCfg7zzh);
                            wHelloTiny  = ImGui::MeasureMarkdownLineWidth("<tiny>Hello</tiny>", 18, &mdCfg7zzh);

                            // Bold cell parity & header cell bold measurement + literal C++ preservation
                            ImGui::MarkdownConfig boldCfg7zzh = mdCfg7zzh;
                            boldCfg7zzh.boldFont = atlasFonts.wideBold24;
                            wBoldPlain  = measCell("<b>Wind direction toggle</b>", false, boldCfg7zzh);
                            wBoldNested = measCell("<b><color=#ffd27d>Wind direction toggle</color></b>", false, boldCfg7zzh);
                            wHeaderCell = measCell("Command", true, boldCfg7zzh);
                            wBodyCell   = measCell("Command", false, boldCfg7zzh);
                            const char* sCpp7zzh = "C++ API";
                            wCppText    = ImGui::MeasureMarkdownLineWidth(sCpp7zzh, 7, &mdCfg7zzh);
                            wCppRaw     = atlasFonts.regular16->CalcTextSizeA(
                                ImGui::MarkdownDetail::GetNativeFontPixelSize(atlasFonts.regular16),
                                FLT_MAX, 0.0f, sCpp7zzh, sCpp7zzh + 7).x;

                            // Render 2-column GFM table containing <big><badge ... mono>...</badge></big> in Col 0
                            const int tBefore = ImGui::GetCurrentContext()->Tables.GetBufSize();
                            ImGui::MD::TextWrapped(badgeTableMd, &mdCfg7zzh);
                            const int tAfter = ImGui::GetCurrentContext()->Tables.GetBufSize();
                            if (tAfter > tBefore) tblIdx7zzh = tAfter - 1;
                            if (tblIdx7zzh >= 0) {
                                ImGuiTable* tbl = ImGui::GetCurrentContext()->Tables.GetByIndex(tblIdx7zzh);
                                if (tbl && tbl->ColumnsCount == 2) {
                                    tblCol0Given = tbl->Columns[0].WidthGiven;
                                }
                            }

                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }

                        // Delegation parity & exact match to rendered badge width (zero right-edge clipping in table Col 0!)
                        IMGEE_TEST_CHECK(std::fabs(wCellBigMono - wLineBigMono) < 0.05f);
                        IMGEE_TEST_CHECK(wLineBigMono > wLinePlain * 1.15f);
                        IMGEE_TEST_CHECK(std::fabs(wLineBigMono - renderedBigMonoBadgeW) <= 3.0f);
                        IMGEE_TEST_CHECK(tblCol0Given >= renderedBigMonoBadgeW - 0.5f);

#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19200)
                        // On ImGui v1.92+, dynamic size tags scale mono capsules (1.25x) and plain text (0.72x..1.50x)
                        IMGEE_TEST_CHECK(wLineBigMono > wLineMono * 1.15f);
                        IMGEE_TEST_CHECK(wLineBigPlain > wLinePlainBadge * 1.15f);
                        IMGEE_TEST_CHECK(wHelloHuge > wHelloBig * 1.12f);
                        IMGEE_TEST_CHECK(wHelloBig > wHelloReg * 1.18f);
                        IMGEE_TEST_CHECK(wHelloSmall < wHelloReg * 0.92f && wHelloSmall > wHelloTiny * 1.08f);
                        IMGEE_TEST_CHECK(wHelloTiny < wHelloReg * 0.80f);
#else
                        // On pre-1.92 ImGui, <big>/<huge> switch to baked Title/BoldLarge font roles (wideBold24 > regular16)
                        IMGEE_TEST_CHECK(wLineBigPlain > wLinePlainBadge * 1.15f);
                        IMGEE_TEST_CHECK(wLineBigMono >= wLineMono - 0.5f);
                        IMGEE_TEST_CHECK(wHelloBig > wHelloReg * 1.20f);
                        IMGEE_TEST_CHECK(wHelloHuge > wHelloReg * 1.20f);
                        IMGEE_TEST_CHECK(wHelloSmall > 0.0f && wHelloTiny > 0.0f);
#endif

                        // Bold nested cell, header cell bold push, and literal C++ / snake_case preservation
                        IMGEE_TEST_CHECK(std::fabs(wBoldNested - wBoldPlain) < 0.05f);
                        IMGEE_TEST_CHECK(wHeaderCell > wBodyCell * 1.25f);
                        IMGEE_TEST_CHECK(std::fabs(wCppText - wCppRaw) < 0.5f);

                        ImGui::ClearFontRoles();
                        ImGui::GetStyle() = savedSty7zzh;
                        io.DisplaySize    = savedDisp7zzh;
                    }

                    // 7zzi. v1.7.2 StyledText self-closing <icon .../> & <img .../> without preceding space:
                    //       Verify <icon undo/>, <icon undo color=#ffaa00/>, <icon undo orange/>, and <icon undo />
                    //       produce identical non-zero icon layout width (and parsed color), and <img name=foo/>
                    //       passes "foo" without a trailing '/'.
                    {
                        float wTight = 0.0f, wColorHex = 0.0f, wColorBare = 0.0f, wSpaced = 0.0f;
                        int   vtxTight = 0, vtxColorHex = 0, vtxColorBare = 0, vtxSpaced = 0;
                        bool  sawAmberCol = false;
                        static std::string s_LastQueriedImg7zzi;
                        s_LastQueriedImg7zzi.clear();
                        const auto prevResolver7zzi = ImGui::Detail::GetNamedTextureResolver();
                        ImGui::SetNamedTextureResolver([](const char* name, ImVec2* out_sz) -> ImTextureID {
                            s_LastQueriedImg7zzi = name ? name : "";
                            if (out_sz) *out_sz = ImVec2(16.0f, 16.0f);
                            return (ImTextureID)(uintptr_t)1;
                        });

                        io.DeltaTime = 1.0f / 60.0f;
                        ImGui::NewFrame();
                        ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                        ImGui::SetNextWindowSize(ImVec2(420.0f, 220.0f), ImGuiCond_Always);
                        ImGui::Begin("##V172StyledSelfCloseWin", nullptr, ImGuiWindowFlags_NoSavedSettings);

                        ImDrawList* dl7zzi = ImGui::GetWindowDrawList();
                        auto measureStyledIcon = [&](const char* markup, int& outVtx, bool checkAmber) -> float {
                            const int vBefore = dl7zzi->VtxBuffer.Size;
                            ImGui::BeginGroup();
                            ImGui::StyledText("%s", markup);
                            ImGui::EndGroup();
                            const int vAfter = dl7zzi->VtxBuffer.Size;
                            outVtx = vAfter - vBefore;
                            if (checkAmber) {
                                const ImU32 wantAmber = IM_COL32(0xFF, 0xAA, 0x00, 0xFF);
                                for (int vi = vBefore; vi < vAfter; ++vi) {
                                    if (dl7zzi->VtxBuffer[vi].col == wantAmber) {
                                        sawAmberCol = true;
                                        break;
                                    }
                                }
                            }
                            return ImGui::GetItemRectSize().x;
                        };

                        wTight     = measureStyledIcon("<icon undo/>",                vtxTight,     false);
                        wColorHex  = measureStyledIcon("<icon undo color=#ffaa00/>",  vtxColorHex,  true);
                        wColorBare = measureStyledIcon("<icon undo orange/>",         vtxColorBare, false);
                        wSpaced    = measureStyledIcon("<icon undo />",               vtxSpaced,    false);

                        ImGui::StyledText("<img name=smoke_tight_img width=20 height=16/>");

                        ImGui::End();
                        ImGui::Render();
                        CompleteHeadlessRenderTextures();

                        ImGui::SetNamedTextureResolver(prevResolver7zzi);

                        IMGEE_TEST_CHECK(wSpaced > 4.0f);
                        IMGEE_TEST_CHECK(vtxSpaced > 0);
                        IMGEE_TEST_CHECK(std::fabs(wTight - wSpaced) < 0.05f);
                        IMGEE_TEST_CHECK(vtxTight == vtxSpaced);
                        IMGEE_TEST_CHECK(std::fabs(wColorHex - wSpaced) < 0.05f);
                        IMGEE_TEST_CHECK(vtxColorHex == vtxSpaced);
                        IMGEE_TEST_CHECK(sawAmberCol);
                        IMGEE_TEST_CHECK(std::fabs(wColorBare - wSpaced) < 0.05f);
                        IMGEE_TEST_CHECK(vtxColorBare == vtxSpaced);
                        IMGEE_TEST_CHECK(s_LastQueriedImg7zzi == "smoke_tight_img");
                    }

                    // 7zzj. v1.7.2 ExpandInlineMarkdownEmphasisToTags() hygiene:
                    //       Preserve literal/capsule tag bodies (<badge>, <pill>, <key>, <code>, <mono>, <btn>),
                    //       honor CommonMark 6.2 intraword underscores (_, __, ___), preserve C++ / C++17,
                    //       reject whitespace inside delimiters, skip backslash escapes, prevent cross-tag
                    //       spanning, and keep normal inline emphasis intact.
                    {
                        const std::string badgeRepro =
                            "<big><badge bg=#273952 fg=#E6F1FF mono>FlyWithLua/toggle_HUD_style</badge></big>";
                        IMGEE_TEST_CHECK(ImGui::ExpandInlineMarkdownEmphasisToTags(badgeRepro) == badgeRepro);

                        const std::string capsuleMix =
                            "<big><pill>*bold*</pill> <key>Ctrl+_</key> <code>a_b_c</code> <mono>C++ and C++17</mono> <btn>run_all_tests</btn></big>";
                        IMGEE_TEST_CHECK(ImGui::ExpandInlineMarkdownEmphasisToTags(capsuleMix) == capsuleMix);

                        const std::string snakeAndCpp =
                            "<big>my_var_name, foo__bar__baz, a___b___c, and C++ and C++17</big>";
                        IMGEE_TEST_CHECK(ImGui::ExpandInlineMarkdownEmphasisToTags(snakeAndCpp) == snakeAndCpp);

                        const std::string wsAndEscapes =
                            "<big>a * b * c and \\_escaped\\_ and \\*lit\\*</big>";
                        IMGEE_TEST_CHECK(ImGui::ExpandInlineMarkdownEmphasisToTags(wsAndEscapes) == wsAndEscapes);

                        const std::string crossTag =
                            "<big>*unclosed</big> <big>other*</big>";
                        IMGEE_TEST_CHECK(ImGui::ExpandInlineMarkdownEmphasisToTags(crossTag) == crossTag);

                        IMGEE_TEST_CHECK(
                            ImGui::ExpandInlineMarkdownEmphasisToTags("<big>hello _world_ **bold** ~~del~~ ++ins++ `code_1`</big>") ==
                            "<big>hello <i>world</i> <b>bold</b> <s>del</s> <u>ins</u> <code>code_1</code></big>");

                        IMGEE_TEST_CHECK(
                            ImGui::ExpandInlineMarkdownEmphasisToTags("<big>_leading_and_trailing_ and ***both***</big>") ==
                            "<big><i>leading_and_trailing</i> and <bi>both</bi></big>");

                        IMGEE_TEST_CHECK(
                            ImGui::ExpandInlineMarkdownEmphasisToTags("<big>**<color=#ffd27d>bold_color</color>**</big>") ==
                            "<big><b><color=#ffd27d>bold_color</color></b></big>");

                        const std::string overlapTag = "<big>**<color=#fff>bad** overlap</color></big>";
                        IMGEE_TEST_CHECK(ImGui::ExpandInlineMarkdownEmphasisToTags(overlapTag) == overlapTag);

                        IMGEE_TEST_CHECK(
                            ImGui::ExpandInlineMarkdownEmphasisToTags("<big>**a < b** and a < b and _world_ and c > d</big>") ==
                            "<big><b>a < b</b> and a < b and <i>world</i> and c > d</big>");

                        IMGEE_TEST_CHECK(
                            ImGui::ExpandInlineMarkdownEmphasisToTags("<big>Use C++ with ++underline++ and ++i and ++j</big>") ==
                            "<big>Use C++ with <u>underline</u> and ++i and ++j</big>");

                        IMGEE_TEST_CHECK(
                            ImGui::ExpandInlineMarkdownEmphasisToTags("<big>**<badge bg=#273952>foo_bar</badge> text**</big>") ==
                            "<big><b><badge bg=#273952>foo_bar</badge> text</b></big>");
                    }

                    // 7zzk. v1.8.0 ImGui::ToastManager (priority gating, dedupe, wall-clock TTL,
                    //       hover-to-pause, explicit [X] Dismiss vs. Body Consume, hit-rects & Markdown body)
                    {
                        IMGEE_TEST_CHECK(IMGEE_VERSION_NUM >= 10800);
                        ImGui::ToastManager mgr;
                        IMGEE_TEST_CHECK(!mgr.HasActive(100.0));
                        IMGEE_TEST_CHECK(mgr.ActiveCount(100.0) == 0);

                        int consumedCount = 0;
                        int followupPosted = 0;

                        ImGui::ToastRequest rInfo;
                        rInfo.title        = "Navdata Synced";
                        rInfo.body         = "Updated 248 fixes.";
                        rInfo.severity     = ImGui::ToastSeverity::Info;
                        rInfo.priority     = 0;
                        rInfo.duration_sec = 5.0f;
                        rInfo.dedupe_key   = "sync";
                        rInfo.on_click     = [&]() { ++consumedCount; };

                        const uint64_t id1 = mgr.Post(rInfo, 100.0);
                        IMGEE_TEST_CHECK(id1 != 0);
                        IMGEE_TEST_CHECK(mgr.HasActive(100.0));
                        IMGEE_TEST_CHECK(mgr.ActiveCount(100.0) == 1);
                        IMGEE_TEST_CHECK(mgr.HighestActivePriority(100.0) == 0);

                        // Dedupe refreshes in place preserving ID
                        rInfo.body = "Updated 250 fixes.";
                        const uint64_t id1_dedupe = mgr.Post(rInfo, 102.0);
                        IMGEE_TEST_CHECK(id1_dedupe == id1);
                        IMGEE_TEST_CHECK(mgr.ActiveCount(102.0) == 1);

                        // Higher priority accepted; subsequent lower priority dropped (returns 0)
                        ImGui::ToastRequest rWarn;
                        rWarn.title        = "Crosswind Alert";
                        rWarn.body         = "**RWY 25L** `24G31KT` <badge=warning>GUST</badge>";
                        rWarn.severity     = ImGui::ToastSeverity::Warning;
                        rWarn.priority     = 10;
                        rWarn.duration_sec = 5.0f;
                        rWarn.use_markdown = true;
                        rWarn.action_hint  = "Click to open limits";
                        rWarn.on_click     = [&]() {
                            ++consumedCount;
                            // Verify re-entrant Post() inside on_click is safe (old toast already removed!)
                            ImGui::ToastRequest follow;
                            follow.title        = "Acknowledged";
                            follow.body         = "Limits opened.";
                            follow.priority     = 0;
                            follow.duration_sec = 2.0f;
                            if (mgr.Post(follow, 103.0) != 0) {
                                ++followupPosted;
                            }
                        };
                        const uint64_t id2 = mgr.Post(rWarn, 102.5);
                        IMGEE_TEST_CHECK(id2 != 0);
                        IMGEE_TEST_CHECK(mgr.HighestActivePriority(102.5) == 10);

                        ImGui::ToastRequest rLow;
                        rLow.title    = "Low chatter";
                        rLow.priority = 2;
                        IMGEE_TEST_CHECK(mgr.Post(rLow, 103.0) == 0);

                        // Explicit Dismiss clears WITHOUT firing on_click
                        IMGEE_TEST_CHECK(mgr.Dismiss(id1));
                        IMGEE_TEST_CHECK(consumedCount == 0);
                        IMGEE_TEST_CHECK(mgr.ActiveCount(103.0) == 1);

                        // Explicit Consume invokes on_click AFTER removing entry (allowing follow-up Post)
                        IMGEE_TEST_CHECK(mgr.Consume(id2));
                        IMGEE_TEST_CHECK(consumedCount == 1);
                        IMGEE_TEST_CHECK(followupPosted == 1);
                        IMGEE_TEST_CHECK(mgr.ActiveCount(103.0) == 1);
                        IMGEE_TEST_CHECK(mgr.HighestActivePriority(103.0) == 0);

                        // Wall-clock TTL expiration & PruneExpired
                        IMGEE_TEST_CHECK(mgr.HasActive(104.5));
                        IMGEE_TEST_CHECK(!mgr.HasActive(105.5));
                        mgr.PruneExpired(105.5);
                        IMGEE_TEST_CHECK(mgr.ActiveCount(105.5) == 0);

                        // Sticky toast (duration_sec <= 0) never expires automatically
                        ImGui::ToastRequest rSticky;
                        rSticky.title        = "Sticky Notice";
                        rSticky.body         = "Stays until dismissed.";
                        rSticky.duration_sec = 0.0f;
                        rSticky.on_click     = [&]() { ++consumedCount; };
                        const uint64_t idSticky = mgr.Post(rSticky, 200.0);
                        IMGEE_TEST_CHECK(idSticky != 0);
                        IMGEE_TEST_CHECK(mgr.HasActive(1200.0));
                        IMGEE_TEST_CHECK(mgr.DismissActive());
                        IMGEE_TEST_CHECK(consumedCount == 1); // DismissActive never fires on_click
                        IMGEE_TEST_CHECK(!mgr.HasActive(1200.0));

                        // Live Render(): bounding box, hit-rects, hover-to-pause, [X] Dismiss vs. Body Consume
                        ImGui::ToastConfig tcfg;
                        tcfg.max_visible = 1;
                        tcfg.min_width   = 260.0f;
                        tcfg.max_width   = 440.0f;

                        ImGui::ToastRequest rLive;
                        rLive.title          = "Approaching Runway";
                        rLive.body           = "**RWY 24R** -- 1,200 ft remaining.\n\n> [!WARNING]\n> Check flaps.";
                        rLive.severity       = ImGui::ToastSeverity::Error;
                        rLive.priority       = 20;
                        rLive.duration_sec   = 3.0f;
                        rLive.pause_on_hover = true;
                        rLive.use_markdown   = true;
                        rLive.action_hint    = "Click body to acknowledge";
                        rLive.on_click       = [&]() { ++consumedCount; };
                        IMGEE_TEST_CHECK(mgr.Post(rLive, 300.0) != 0);

                        std::vector<ImVec4> hitRects;
                        ImVec2 measuredCard(0.0f, 0.0f);
                        ImVec2 toastWinPos(0.0f, 0.0f);

                        auto renderToastFrame = [&](double t_sec, ImVec2 mouse_pos, bool lmb_down, ImGuiMouseCursor* out_cursor) {
                            ImGuiIO& tio = ImGui::GetIO();
                            tio.DeltaTime = 1.0f / 60.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                            tio.AddMousePosEvent(mouse_pos.x, mouse_pos.y);
                            tio.AddMouseButtonEvent(0, lmb_down);
#else
                            tio.MousePos = mouse_pos;
                            tio.MouseDown[0] = lmb_down;
#endif
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(520.0f, 360.0f), ImGuiCond_Always);
                            ImGui::Begin("ToastSmokeHost7zzk", nullptr, ImGuiWindowFlags_NoDecoration);
                            toastWinPos  = ImGui::GetWindowPos();
                            measuredCard = mgr.Render(tcfg, t_sec, &hitRects);
                            if (out_cursor) *out_cursor = ImGui::GetMouseCursor();
                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        };

                        ImGuiMouseCursor cur = ImGuiMouseCursor_Arrow;
                        // Frame 1: render with mouse away -> measures card & populates 1 hit rect
                        renderToastFrame(300.5, ImVec2(5.0f, 5.0f), false, &cur);
                        IMGEE_TEST_CHECK(measuredCard.x >= 260.0f && measuredCard.x <= 440.0f);
                        IMGEE_TEST_CHECK(measuredCard.y >= 38.0f);
                        IMGEE_TEST_CHECK(hitRects.size() == 1);

                        // Hover center of card body -> freezes TTL even across +5.0s elapsed!
                        const ImVec2 cardCenter(
                            toastWinPos.x + (hitRects[0].x + hitRects[0].z) * 0.5f + 30.0f,
                            toastWinPos.y + (hitRects[0].y + hitRects[0].w) * 0.5f);
                        renderToastFrame(301.0, cardCenter, false, &cur);
                        IMGEE_TEST_CHECK(cur == ImGuiMouseCursor_Hand);
                        renderToastFrame(306.0, cardCenter, false, &cur);
                        IMGEE_TEST_CHECK(mgr.HasActive(306.0)); // Still alive due to hover-to-pause!

                        // Click card body -> Consume fires on_click and clears toast
                        const int beforeBodyConsume = consumedCount;
                        renderToastFrame(306.1, cardCenter, true, &cur);
                        renderToastFrame(306.2, cardCenter, false, &cur);
                        IMGEE_TEST_CHECK(consumedCount == beforeBodyConsume + 1);
                        IMGEE_TEST_CHECK(!mgr.HasActive(306.2));

                        // Post another toast & click left-side [X] button -> Dismiss (NO on_click!)
                        rLive.on_click = [&]() { ++consumedCount; };
                        IMGEE_TEST_CHECK(mgr.Post(rLive, 310.0) != 0);
                        renderToastFrame(310.1, ImVec2(5.0f, 5.0f), false, &cur);
                        IMGEE_TEST_CHECK(hitRects.size() == 1);
                        const ImVec2 xBtnPos(
                            toastWinPos.x + hitRects[0].x + 22.0f,
                            toastWinPos.y + hitRects[0].y + 16.0f);
                        const int beforeXDismiss = consumedCount;
                        renderToastFrame(310.2, xBtnPos, false, &cur);
                        IMGEE_TEST_CHECK(cur == ImGuiMouseCursor_Hand);
                        renderToastFrame(310.3, xBtnPos, true, &cur);
                        renderToastFrame(310.4, xBtnPos, false, &cur);
                        IMGEE_TEST_CHECK(consumedCount == beforeXDismiss);
                        IMGEE_TEST_CHECK(!mgr.HasActive(310.4));

                        // Stack mode (max_visible = 3) returns 3 hit rects
                        tcfg.max_visible = 3;
                        ImGui::ToastRequest sReq;
                        sReq.title = "Alert A"; sReq.body = "Body A"; sReq.duration_sec = 5.0f;
                        mgr.Post(sReq, 320.0);
                        sReq.title = "Alert B"; sReq.body = "Body B";
                        mgr.Post(sReq, 320.1);
                        sReq.title = "Alert C"; sReq.body = "Body C";
                        mgr.Post(sReq, 320.2);
                        renderToastFrame(320.3, ImVec2(5.0f, 5.0f), false, &cur);
                        IMGEE_TEST_CHECK(hitRects.size() == 3);
                        mgr.DismissAll();
                        IMGEE_TEST_CHECK(!mgr.HasActive(320.3));

                        // 7zzl. v1.8.0 Adaptive 3-Tier [Gear] Configurator Popover (WindowChrome)
                        {
                            ImGui::WindowChromeConfig wcfg;
                            wcfg.tier                 = ImGui::WindowChromeTier::Widget;
                            wcfg.enable_zoom          = true;
                            wcfg.enable_theme         = true;
                            wcfg.enable_glass         = true;
                            wcfg.enable_opacity       = true;
                            wcfg.enable_cursor_toggle = true;
                            wcfg.enable_row1          = true;

                            ImGui::WindowChromeHost whost;
                            whost.is_self_decorated     = true;
                            whost.is_in_front           = true;
                            whost.supports_transparency = true;
                            whost.is_resizable          = true;
                            whost.scale_on_zoom         = true;

                            ImVec2 fullSz(0.0f, 0.0f);
                            ImVec2 compactSz(0.0f, 0.0f);

                            auto runChromePopoverCase = [&](const char* winName, ImVec2 hostSize,
                                                            float& outPopupH, float& outScrollMaxY, float& outInnerFontSz) {
                                ImGui::WindowChromeState wst;
                                wst.configurator_open = true;
                                outPopupH = 0.0f;
                                outScrollMaxY = 999.0f;
                                outInnerFontSz = 0.0f;
                                for (int f = 0; f < 4; ++f) {
                                    ImGuiIO& wio = ImGui::GetIO();
                                    wio.DeltaTime = 1.0f / 60.0f;
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                                    wio.AddMousePosEvent(5.0f, 5.0f);
                                    wio.AddMouseButtonEvent(0, false);
#else
                                    wio.MousePos = ImVec2(5.0f, 5.0f);
                                    wio.MouseDown[0] = false;
#endif
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(hostSize, ImGuiCond_Always);
                                    ImGui::Begin(winName, nullptr, ImGuiWindowFlags_NoDecoration);
                                    if (f == 0 && fullSz.y <= 0.0f) {
                                        compactSz = ImGui::CalcChromeConfiguratorMinSize(wcfg, &fullSz);
                                    }
                                    ImGui::DrawWindowChromeBar(wcfg, whost, wst);
                                    // Inspect the open configurator popup window via public BeginPopup()
                                    ImGui::PushID("##imgee_wc");
                                    if (ImGui::BeginPopup("##wc_configurator_popup")) {
                                        outPopupH     = ImGui::GetWindowSize().y;
                                        outScrollMaxY = ImGui::GetScrollMaxY();
                                        outInnerFontSz = ImGui::GetFontSize();
                                        ImGui::EndPopup();
                                    }
                                    ImGui::PopID();
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                            };

                            float hTier0 = 0.0f, smTier0 = 999.0f, fsTier0 = 0.0f;
                            float hTier1 = 0.0f, smTier1 = 999.0f, fsTier1 = 0.0f;
                            float hTier2 = 0.0f, smTier2 = 999.0f, fsTier2 = 0.0f;

                            // Tier 0: Tall host (440x380) -> full spacious layout
                            runChromePopoverCase("WCTier0_7zzl", ImVec2(440.0f, 380.0f), hTier0, smTier0, fsTier0);
                            IMGEE_TEST_CHECK(compactSz.x >= 240.0f);
                            IMGEE_TEST_CHECK(compactSz.y > 60.0f);
                            IMGEE_TEST_CHECK(fullSz.y > compactSz.y + 15.0f);
                            IMGEE_TEST_CHECK(hTier0 > 0.0f);
                            IMGEE_TEST_CHECK(smTier0 <= 0.5f);

                            // Tier 1: Compact host (440x200, live FWL Frame Times Info repro!) -> compact 1.0x, ZERO scrollbar!
                            runChromePopoverCase("WCTier1_7zzl", ImVec2(440.0f, 200.0f), hTier1, smTier1, fsTier1);
                            IMGEE_TEST_CHECK(hTier1 > 0.0f);
                            IMGEE_TEST_CHECK(hTier1 < hTier0 - 10.0f);
                            IMGEE_TEST_CHECK(smTier1 <= 0.5f);

                            // Tier 2: Ultra-compact host (320x132, rem_h < compact_h) -> smooth scale-down <= 1.0x!
                            runChromePopoverCase("WCTier2_7zzl", ImVec2(320.0f, 132.0f), hTier2, smTier2, fsTier2);
                            IMGEE_TEST_CHECK(hTier2 > 0.0f);
                            IMGEE_TEST_CHECK(hTier2 < hTier1);
                            IMGEE_TEST_CHECK(ImGui::WindowChromeDetail::GetChromeFontScaleOverride() == 1.0f);
                        }

                        // 7zzm. v1.8.0 Unified Icon Resolution (Named Texture -> Vector Fallback)
                        {
                            static const ImTextureID kTexRadar7zzm = (ImTextureID)(uintptr_t)0x51A0u;
                            static const ImTextureID kTexGear7zzm  = (ImTextureID)(uintptr_t)0x51B0u;
                            static const ImTextureID kTexInfo7zzm  = (ImTextureID)(uintptr_t)0x51C0u;
                            static bool s_OverrideInfo7zzm = false;

                            auto mockNamedResolver7zzm = [](const char* name, ImVec2* outSize) -> ImTextureID {
                                if (!name) return (ImTextureID)0;
                                if (std::strcmp(name, "custom_radar") == 0) {
                                    if (outSize) *outSize = ImVec2(32.0f, 16.0f); // 2:1 non-square texture
                                    return kTexRadar7zzm;
                                }
                                if (std::strcmp(name, "gear") == 0) {
                                    if (outSize) *outSize = ImVec2(24.0f, 24.0f);
                                    return kTexGear7zzm;
                                }
                                if (s_OverrideInfo7zzm && std::strcmp(name, "info") == 0) {
                                    if (outSize) *outSize = ImVec2(20.0f, 20.0f);
                                    return kTexInfo7zzm;
                                }
                                return (ImTextureID)0;
                            };

                            ImGui::Detail::NamedTextureResolverFn savedResolver = ImGui::Detail::GetNamedTextureResolver();
                            ImGui::SetNamedTextureResolver(mockNamedResolver7zzm);

                            // Verify ResolveNamedIconTexture & IsResolvableIcon priority (named texture -> vector fallback)
                            ImVec2 qSz(0.0f, 0.0f);
                            IMGEE_TEST_CHECK(ImGui::ResolveNamedIconTexture("custom_radar", &qSz) == kTexRadar7zzm);
                            IMGEE_TEST_CHECK(std::fabs(qSz.x - 32.0f) < 0.01f && std::fabs(qSz.y - 16.0f) < 0.01f);
                            IMGEE_TEST_CHECK(ImGui::IsResolvableIcon("custom_radar"));

                            // Built-in override works by exact name AND canonical alias ("ICON_GEAR", "settings")
                            IMGEE_TEST_CHECK(ImGui::ResolveNamedIconTexture("gear", &qSz) == kTexGear7zzm);
                            IMGEE_TEST_CHECK(ImGui::ResolveNamedIconTexture("ICON_GEAR", &qSz) == kTexGear7zzm);
                            IMGEE_TEST_CHECK(ImGui::ResolveNamedIconTexture("settings", &qSz) == kTexGear7zzm);

                            // Unregistered built-in icon returns 0 from texture resolver, true from IsResolvableIcon (vector fallback)
                            IMGEE_TEST_CHECK(ImGui::ResolveNamedIconTexture("undo", nullptr) == (ImTextureID)0);
                            IMGEE_TEST_CHECK(ImGui::IsResolvableIcon("undo"));
                            IMGEE_TEST_CHECK(!ImGui::IsResolvableIcon("nonexistent_xyzzy_icon"));

                            auto markCmdStart = [](ImDrawList* dl) -> int {
                                if (!dl || dl->CmdBuffer.Size == 0) return 0;
                                return (dl->CmdBuffer.back().ElemCount == 0)
                                    ? (dl->CmdBuffer.Size - 1)
                                    : dl->CmdBuffer.Size;
                            };
                            auto drawListHasTex = [](ImDrawList* dl, ImTextureID want, int startCmd) -> bool {
                                if (!dl) return false;
                                for (int c = startCmd; c < dl->CmdBuffer.Size; ++c) {
                                    if (dl->CmdBuffer[c].ElemCount > 0 && dl->CmdBuffer[c].GetTexID() == want) {
                                        return true;
                                    }
                                }
                                return false;
                            };

                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(720.0f, 520.0f), ImGuiCond_Always);
                            ImGui::Begin("UnifiedIconsSmoke7zzm", nullptr, ImGuiWindowFlags_NoDecoration);
                            ImDrawList* dl = ImGui::GetWindowDrawList();

                            // 1. ImGui::Icon (named texture custom 2:1 aspect, named override of built-in, vector fallback)
                            int c0 = markCmdStart(dl);
                            ImGui::Icon("custom_radar", 16.0f);
                            const float radarW = ImGui::GetItemRectSize().x;
                            IMGEE_TEST_CHECK(std::fabs(radarW - 32.0f) < 1.0f); // 2:1 aspect preserved!
                            IMGEE_TEST_CHECK(drawListHasTex(dl, kTexRadar7zzm, c0));

                            c0 = markCmdStart(dl);
                            ImGui::Icon("gear", 16.0f);
                            IMGEE_TEST_CHECK(drawListHasTex(dl, kTexGear7zzm, c0));

                            c0 = markCmdStart(dl);
                            const int vtxBeforeUndo = dl->VtxBuffer.Size;
                            ImGui::Icon("undo", 16.0f);
                            IMGEE_TEST_CHECK(dl->VtxBuffer.Size > vtxBeforeUndo);
                            IMGEE_TEST_CHECK(!drawListHasTex(dl, kTexGear7zzm, c0));

                            // 2. IconButton & ButtonIcon
                            c0 = markCmdStart(dl);
                            ImGui::IconButton("##ib_radar_7zzm", "custom_radar");
                            IMGEE_TEST_CHECK(drawListHasTex(dl, kTexRadar7zzm, c0));

                            c0 = markCmdStart(dl);
                            ImGui::ButtonIcon("Settings##bi_gear_7zzm", "gear");
                            IMGEE_TEST_CHECK(drawListHasTex(dl, kTexGear7zzm, c0));

                            // 3. StyledText (<icon .../> and :shortcode:, preserving timestamps like 12:34:56)
                            c0 = markCmdStart(dl);
                            ImGui::StyledTextUnformatted("<icon custom_radar/> :custom_radar: <icon gear/> :undo: at 12:34:56");
                            IMGEE_TEST_CHECK(drawListHasTex(dl, kTexRadar7zzm, c0));
                            IMGEE_TEST_CHECK(drawListHasTex(dl, kTexGear7zzm, c0));

                            // 4. MarkdownExt (<icon>, :shortcode:, badges, ButtonMD, and GFM callout override)
                            s_OverrideInfo7zzm = true;
                            c0 = markCmdStart(dl);
                            const std::string mdUnified =
                                "Radar :custom_radar: and <icon gear /> and <badge><icon gear /> Override</badge> "
                                "and <badge icon=custom_radar>TexBadge</badge>\n\n"
                                "> [!NOTE]\n> Overridden callout icon.\n";
                            ImGui::MarkdownExt(mdUnified.c_str(), mdUnified.size(), nullptr);
                            IMGEE_TEST_CHECK(drawListHasTex(dl, kTexRadar7zzm, c0));
                            IMGEE_TEST_CHECK(drawListHasTex(dl, kTexGear7zzm, c0));
                            IMGEE_TEST_CHECK(drawListHasTex(dl, kTexInfo7zzm, c0));

                            c0 = markCmdStart(dl);
                            ImGui::ButtonMD("<icon custom_radar /> Scan##bmd_radar_7zzm");
                            IMGEE_TEST_CHECK(drawListHasTex(dl, kTexRadar7zzm, c0));

                            s_OverrideInfo7zzm = false;
                            ImGui::SetNamedTextureResolver(savedResolver);

                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }

                        // 7zzn. Verify v1.8.0 ToastManager top-center left-drag grip handle, rich action_hint,
                        //       and markup-aware width measurement (extensions/Toast/imgui_toast.h)
                        {
#if !defined(IMGEE_TOAST_DRAG_HANDLE_DEFINED)
#error "IMGEE_TOAST_DRAG_HANDLE_DEFINED must be defined by extensions/Toast/imgui_toast.h"
#endif
                            ImGui::ToastManager gripMgr;
                            int gripConsumed = 0;

                            ImGui::ToastRequest gripReq;
                            gripReq.dedupe_key   = "xraas_grip_test";
                            gripReq.title        = "Runway Advisory";
                            gripReq.body         = "Approaching **RWY 28R** with <pill>CAT III</pill> active.";
                            gripReq.action_hint  = "Click to acknowledge -- <icon close /> to dismiss";
                            gripReq.use_markdown = true;
                            gripReq.severity     = ImGui::ToastSeverity::Warning;
                            gripReq.duration_sec = 0.0f;
                            gripReq.on_click     = [&]() { ++gripConsumed; };
                            gripMgr.Post(gripReq, 200.0);

                            ImGui::ToastConfig gripCfg;
                            gripCfg.show_drag_handle = false;
                            gripCfg.fade_in_sec      = 0.0f;

                            // 1. Default show_drag_handle=false -> GetLastDragHandleRect() is zero
                            {
                                io.DeltaTime   = 1.0f / 60.0f;
                                io.MousePos    = ImVec2(10.0f, 10.0f);
                                io.MouseDown[0] = false;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(100.0f, 100.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(480.0f, 220.0f), ImGuiCond_Always);
                                ImGui::Begin("##toast_grip_off_7zzn", nullptr, ImGuiWindowFlags_NoDecoration);
                                gripMgr.Render(gripCfg, 200.0, nullptr);
                                const ImVec4 zeroGrip = gripMgr.GetLastDragHandleRect();
                                IMGEE_TEST_CHECK(zeroGrip.x == 0.0f && zeroGrip.y == 0.0f && zeroGrip.z == 0.0f && zeroGrip.w == 0.0f);
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }

                            // 2. Enable show_drag_handle=true -> valid centered grip rect clear of [X],
                            //    ResizeAll cursor on hover, and clicking grip NEVER triggers Consume()
                            gripCfg.show_drag_handle = true;
                            ImVec4 localGrip(0.0f, 0.0f, 0.0f, 0.0f);
                            ImVec4 localCard(0.0f, 0.0f, 0.0f, 0.0f);
                            {
                                io.DeltaTime   = 1.0f / 60.0f;
                                io.MousePos    = ImVec2(10.0f, 10.0f);
                                io.MouseDown[0] = false;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(100.0f, 100.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(480.0f, 220.0f), ImGuiCond_Always);
                                ImGui::Begin("##toast_grip_on_7zzn", nullptr, ImGuiWindowFlags_NoDecoration);
                                std::vector<ImVec4> rects;
                                gripMgr.Render(gripCfg, 200.1, &rects);
                                localGrip = gripMgr.GetLastDragHandleRect();
                                IMGEE_TEST_CHECK(rects.size() == 1);
                                if (!rects.empty()) localCard = rects[0];
                                IMGEE_TEST_CHECK(localGrip.z > localGrip.x + 12.0f);
                                IMGEE_TEST_CHECK(localGrip.w > localGrip.y + 7.0f);
                                IMGEE_TEST_CHECK(localGrip.x > localCard.x + 24.0f); // Clear of left [X] button
                                IMGEE_TEST_CHECK(localGrip.z <= localCard.z);
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }

                            const ImVec2 gripCenterScreen(
                                100.0f + (localGrip.x + localGrip.z) * 0.5f,
                                100.0f + (localGrip.y + localGrip.w) * 0.5f);
                            // Frame A: hover grip -> ResizeAll cursor
                            {
                                io.DeltaTime   = 1.0f / 60.0f;
                                io.MousePos    = gripCenterScreen;
                                io.MouseDown[0] = false;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(100.0f, 100.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(480.0f, 220.0f), ImGuiCond_Always);
                                ImGui::Begin("##toast_grip_on_7zzn", nullptr, ImGuiWindowFlags_NoDecoration);
                                gripMgr.Render(gripCfg, 200.2, nullptr);
                                IMGEE_TEST_CHECK(ImGui::GetMouseCursor() == ImGuiMouseCursor_ResizeAll);
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }
                            // Frame B & C: click + release inside grip -> must NOT consume!
                            for (int step = 0; step < 2; ++step) {
                                io.DeltaTime    = 1.0f / 60.0f;
                                io.MousePos     = gripCenterScreen;
                                io.MouseDown[0] = (step == 0);
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(100.0f, 100.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(480.0f, 220.0f), ImGuiCond_Always);
                                ImGui::Begin("##toast_grip_on_7zzn", nullptr, ImGuiWindowFlags_NoDecoration);
                                gripMgr.Render(gripCfg, 200.3 + step * 0.05, nullptr);
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }
                            IMGEE_TEST_CHECK(gripConsumed == 0);
                            IMGEE_TEST_CHECK(gripMgr.HasActive());

                            // Frame D & E: click + release on body (below grip, right of [X]) -> DOES consume!
                            const ImVec2 bodyCenterScreen(
                                100.0f + (localCard.x + localCard.z) * 0.55f,
                                100.0f + localGrip.w + (localCard.w - localGrip.w) * 0.5f);
                            for (int step = 0; step < 3; ++step) {
                                io.DeltaTime    = 1.0f / 60.0f;
                                io.MousePos     = bodyCenterScreen;
                                io.MouseDown[0] = (step == 1);
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(100.0f, 100.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(480.0f, 220.0f), ImGuiCond_Always);
                                ImGui::Begin("##toast_grip_on_7zzn", nullptr, ImGuiWindowFlags_NoDecoration);
                                gripMgr.Render(gripCfg, 200.5 + step * 0.05, nullptr);
                                if (step == 0) {
                                    IMGEE_TEST_CHECK(ImGui::GetMouseCursor() == ImGuiMouseCursor_Hand);
                                }
                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }
                            IMGEE_TEST_CHECK(gripConsumed == 1);
                            IMGEE_TEST_CHECK(!gripMgr.HasActive());

                            // Idle render resets GetLastDragHandleRect() back to zero
                            {
                                io.DeltaTime    = 1.0f / 60.0f;
                                io.MousePos     = ImVec2(10.0f, 10.0f);
                                io.MouseDown[0] = false;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(100.0f, 100.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(480.0f, 220.0f), ImGuiCond_Always);
                                ImGui::Begin("##toast_grip_on_7zzn", nullptr, ImGuiWindowFlags_NoDecoration);
                                gripMgr.Render(gripCfg, 200.8, nullptr);
                                const ImVec4 idleGrip = gripMgr.GetLastDragHandleRect();
                                IMGEE_TEST_CHECK(idleGrip.x == 0.0f && idleGrip.y == 0.0f && idleGrip.z == 0.0f && idleGrip.w == 0.0f);

                                // 3. Markup-aware width measurement avoids inflating width with tag syntax
                                const std::string richHint =
                                    "<pill bg=#1B3B5A fg=#E6F1FF>Click</pill> -- <icon close color=#FFAA00 /> to dismiss";
                                const float rawHintW = ImGui::ToastDetail::MeasureMaxLineWidth(richHint);
                                const float visHintW = ImGui::ToastDetail::MeasureVisualMaxLineWidth(richHint, true);
                                IMGEE_TEST_CHECK(ImGui::ToastDetail::HasStyledHintMarkup(richHint));
                                IMGEE_TEST_CHECK(ImGui::ToastDetail::HasStyledHintMarkup("Press :gear: for options"));
                                IMGEE_TEST_CHECK(!ImGui::ToastDetail::HasStyledHintMarkup("Updated at 12:34:56 UTC"));
                                IMGEE_TEST_CHECK(visHintW > 30.0f);
                                IMGEE_TEST_CHECK(visHintW < rawHintW - 60.0f);

                                // Render rich StyledTextWrapped action_hint even when use_markdown=false
                                ImGui::ToastRequest styledHintReq;
                                styledHintReq.title        = "Styled Hint";
                                styledHintReq.body         = "Plain body text.";
                                styledHintReq.action_hint  = richHint;
                                styledHintReq.use_markdown = false;
                                styledHintReq.duration_sec = 0.0f;
                                gripMgr.Post(styledHintReq, 201.0);
                                ImGui::ToastConfig wideCfg = gripCfg;
                                wideCfg.max_width = 560.0f;
                                const ImVec2 styledSz = gripMgr.Render(wideCfg, 201.0, nullptr);
                                IMGEE_TEST_CHECK(styledSz.x > 140.0f && styledSz.x < 460.0f);
                                IMGEE_TEST_CHECK(styledSz.y > 40.0f);
                                gripMgr.DismissAll();
                                const ImVec4 clearedGrip = gripMgr.GetLastDragHandleRect();
                                IMGEE_TEST_CHECK(clearedGrip.x == 0.0f && clearedGrip.z == 0.0f);

                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }
                        }

                        // 7zzo. Verify v1.8.0 GFM table borderless & noheader directives (before OR after table)
                        //       plus exact CalcMarkdownSize() width/height parity (extensions/Markdown/imgui_markdown.h)
                        {
                            io.DeltaTime    = 1.0f / 60.0f;
                            io.MousePos     = ImVec2(10.0f, 10.0f);
                            io.MouseDown[0] = false;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(640.0f, 480.0f), ImGuiCond_Always);
                            ImGui::Begin("##md_table_directives_7zzo", nullptr, ImGuiWindowFlags_NoDecoration);

                            const std::string baseTable =
                                "| VeryLongPlaceholderHeaderColumnZero | VeryLongPlaceholderHeaderColumnOne |\n"
                                "| --- | --- |\n"
                                "| <pill>ON</pill> | Active |\n"
                                "| <pill>OFF</pill> | Idle |\n";
                            const std::string preBorderlessNoHeader =
                                "<!-- table: borderless noheader -->\n" + baseTable;
                            const std::string postBorderlessNoHeader =
                                baseTable + "<!-- table: borderless noheader -->\n";
                            const std::string prePresetAliases =
                                "<!-- table-preset: no-borders headerless -->\n" + baseTable;
                            const std::string preBorderlessOnly =
                                "<!-- table: borderless -->\n" + baseTable;
                            const std::string strayDirective =
                                "<!-- table: borderless noheader -->\nJust a regular paragraph line.\n";

                            ImGui::MarkdownConfig tblCfg;
                            tblCfg.wrapWidth = -1.0f;

                            const ImVec2 szStandard = ImGui::MD::CalcMarkdownSize(
                                ImGui::GetID("##tbl_std_7zzo"), 1, baseTable, 0.0f, 1.0f, &tblCfg);
                            const ImVec2 szPreBoth = ImGui::MD::CalcMarkdownSize(
                                ImGui::GetID("##tbl_pre_7zzo"), 1, preBorderlessNoHeader, 0.0f, 1.0f, &tblCfg);
                            const ImVec2 szPostBoth = ImGui::MD::CalcMarkdownSize(
                                ImGui::GetID("##tbl_post_7zzo"), 1, postBorderlessNoHeader, 0.0f, 1.0f, &tblCfg);
                            const ImVec2 szAlias = ImGui::MD::CalcMarkdownSize(
                                ImGui::GetID("##tbl_alias_7zzo"), 1, prePresetAliases, 0.0f, 1.0f, &tblCfg);
                            const ImVec2 szBorderlessOnly = ImGui::MD::CalcMarkdownSize(
                                ImGui::GetID("##tbl_bl_7zzo"), 1, preBorderlessOnly, 0.0f, 1.0f, &tblCfg);
                            const ImVec2 szStray = ImGui::MD::CalcMarkdownSize(
                                ImGui::GetID("##tbl_stray_7zzo"), 1, strayDirective, 0.0f, 1.0f, &tblCfg);
                            const ImVec2 szPlainPara = ImGui::MD::CalcMarkdownSize(
                                ImGui::GetID("##tbl_para_7zzo"), 1, std::string("Just a regular paragraph line.\n"), 0.0f, 1.0f, &tblCfg);

                            // noheader removes header row height AND excludes long placeholder header widths
                            IMGEE_TEST_CHECK(szPreBoth.y > 20.0f);
                            IMGEE_TEST_CHECK(szPreBoth.y <= szStandard.y - 14.0f);
                            IMGEE_TEST_CHECK(szPreBoth.x < szStandard.x - 80.0f);

                            // Pre-table, post-table, and alias forms produce identical measured bounds
                            IMGEE_TEST_CHECK(std::fabs(szPreBoth.x - szPostBoth.x) < 1.5f);
                            IMGEE_TEST_CHECK(std::fabs(szPreBoth.y - szPostBoth.y) < 1.5f);
                            IMGEE_TEST_CHECK(std::fabs(szPreBoth.x - szAlias.x) < 1.5f);
                            IMGEE_TEST_CHECK(std::fabs(szPreBoth.y - szAlias.y) < 1.5f);

                            // Repeated measurement of the exact same table (Pass-2 tooltip parity on ImGui v1.84.2+)
                            const ImVec2 szPreBothPass2 = ImGui::MD::CalcMarkdownSize(
                                ImGui::GetID("##tbl_pre_7zzo"), 2, preBorderlessNoHeader, 0.0f, 1.0f, &tblCfg);
                            IMGEE_TEST_CHECK(std::fabs(szPreBothPass2.x - szPreBoth.x) < 1.5f);
                            IMGEE_TEST_CHECK(std::fabs(szPreBothPass2.y - szPreBoth.y) < 1.5f);

                            // borderless-only still drops border/outer-padding width overhead vs bordered
                            IMGEE_TEST_CHECK(szBorderlessOnly.x < szStandard.x - 4.0f);

                            // Stray <!-- table: ... --> without a following table stays completely silent
                            IMGEE_TEST_CHECK(std::fabs(szStray.x - szPlainPara.x) < 1.5f);
                            IMGEE_TEST_CHECK(std::fabs(szStray.y - szPlainPara.y) < 1.5f);

                            // Live render pass for pre-table, post-table, and legacy post-table preset width
                            const std::string legacyPostPreset =
                                "| Col A | Col B |\n| --- | --- |\n| 1 | 2 |\n<!-- table-preset: width=260 -->\n";
                            ImGui::MarkdownExt(preBorderlessNoHeader.c_str(), preBorderlessNoHeader.size(), &tblCfg);
                            ImGui::MarkdownExt(postBorderlessNoHeader.c_str(), postBorderlessNoHeader.size(), &tblCfg);
                            ImGui::MarkdownExt(legacyPostPreset.c_str(), legacyPostPreset.size(), &tblCfg);

                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }

                        // 7zzp. Verify v1.8.0 MarkdownHeadingFormat::spaceAfter bottom breathing room
                        //       + IMGUI_NAMED_TEXTURE_RESOLVER_EPOCH_DEFINED standalone guard
                        {
#if !defined(IMGUI_NAMED_TEXTURE_RESOLVER_EPOCH_DEFINED)
#error "IMGUI_NAMED_TEXTURE_RESOLVER_EPOCH_DEFINED must be defined independently"
#endif
                            const uint32_t epochBefore = ImGui::Detail::GetNamedTextureResolverEpoch();
                            ImGui::Detail::NamedTextureResolverFn prevRes7zzp = ImGui::Detail::GetNamedTextureResolver();
                            ImGui::SetNamedTextureResolver(prevRes7zzp);
                            IMGEE_TEST_CHECK(ImGui::Detail::GetNamedTextureResolverEpoch() == epochBefore + 1u);

                            // Aggregate-init backward compatibility: { font, separator } leaves spaceAfter == 3.0f
                            ImGui::MarkdownHeadingFormat legacyAggInit = { nullptr, true };
                            IMGEE_TEST_CHECK(std::fabs(legacyAggInit.spaceAfter - 3.0f) < 0.001f);

                            io.DeltaTime    = 1.0f / 60.0f;
                            io.MousePos     = ImVec2(10.0f, 10.0f);
                            io.MouseDown[0] = false;
                            ImGui::NewFrame();
                            ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                            ImGui::SetNextWindowSize(ImVec2(520.0f, 420.0f), ImGuiCond_Always);
                            ImGui::Begin("##md_heading_space_after_7zzp", nullptr, ImGuiWindowFlags_NoDecoration);

                            const std::string mdH3Pill = "### Advisory Status\n<pill>READY</pill>";
                            const std::string mdH2Pill = "## Advisory Status\n<pill>READY</pill>";
                            const std::string mdH3Directive9 = "<!-- doc-style: h3-space-after=9 -->\n" + mdH3Pill;
                            const std::string mdH3Directive0 = "<!-- doc-style: h3-space-after=0 -->\n" + mdH3Pill;

                            ImGui::MarkdownConfig hCfg0;
                            hCfg0.headingFormats[1].separator  = true;
                            hCfg0.headingFormats[1].spaceAfter = 0.0f;
                            hCfg0.headingFormats[2].separator  = false;
                            hCfg0.headingFormats[2].spaceAfter = 0.0f;

                            ImGui::MarkdownConfig hCfgDefault;
                            hCfgDefault.headingFormats[1].separator = true;
                            hCfgDefault.headingFormats[2].separator = false;
                            // Default spaceAfter == 3.0f

                            ImGui::MarkdownConfig hCfg9 = hCfgDefault;
                            hCfg9.headingFormats[1].spaceAfter = 9.0f;
                            hCfg9.headingFormats[2].spaceAfter = 9.0f;

                            // Both separator=true (H2) and separator=false (H3) respect spaceAfter in CalcMarkdownSize
                            // (which runs with ItemSpacing.y == 0.0f, matching TimedTooltip!)
                            const ImVec2 h3Sz0   = ImGui::MD::CalcMarkdownSize(ImGui::GetID("##h3_0_7zzp"), 1, mdH3Pill, 0.0f, 1.0f, &hCfg0);
                            const ImVec2 h3SzDef = ImGui::MD::CalcMarkdownSize(ImGui::GetID("##h3_3_7zzp"), 1, mdH3Pill, 0.0f, 1.0f, &hCfgDefault);
                            const ImVec2 h3Sz9   = ImGui::MD::CalcMarkdownSize(ImGui::GetID("##h3_9_7zzp"), 1, mdH3Pill, 0.0f, 1.0f, &hCfg9);
                            const ImVec2 h3Dir9  = ImGui::MD::CalcMarkdownSize(ImGui::GetID("##h3_d9_7zzp"), 1, mdH3Directive9, 0.0f, 1.0f, &hCfgDefault);
                            const ImVec2 h3Dir0  = ImGui::MD::CalcMarkdownSize(ImGui::GetID("##h3_d0_7zzp"), 1, mdH3Directive0, 0.0f, 1.0f, &hCfgDefault);

                            IMGEE_TEST_CHECK(h3SzDef.y >= h3Sz0.y + 2.5f);
                            IMGEE_TEST_CHECK(h3Sz9.y >= h3SzDef.y + 5.5f);
                            IMGEE_TEST_CHECK(std::fabs(h3Dir9.y - h3Sz9.y) < 1.0f);
                            IMGEE_TEST_CHECK(std::fabs(h3Dir0.y - h3Sz0.y) < 1.0f);

                            const ImVec2 h2Sz0   = ImGui::MD::CalcMarkdownSize(ImGui::GetID("##h2_0_7zzp"), 1, mdH2Pill, 0.0f, 1.0f, &hCfg0);
                            const ImVec2 h2SzDef = ImGui::MD::CalcMarkdownSize(ImGui::GetID("##h2_3_7zzp"), 1, mdH2Pill, 0.0f, 1.0f, &hCfgDefault);
                            const ImVec2 h2Sz9   = ImGui::MD::CalcMarkdownSize(ImGui::GetID("##h2_9_7zzp"), 1, mdH2Pill, 0.0f, 1.0f, &hCfg9);

                            IMGEE_TEST_CHECK(h2SzDef.y >= h2Sz0.y + 2.5f);
                            IMGEE_TEST_CHECK(h2Sz9.y >= h2SzDef.y + 5.5f);

                            // Live render with ItemSpacing.y == 0 (TimedTooltip environment)
                            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
                            const float yStart7zzp = ImGui::GetCursorScreenPos().y;
                            ImGui::MarkdownExt(mdH2Pill.c_str(), mdH2Pill.size(), &hCfg0);
                            const float yAfter0 = ImGui::GetCursorScreenPos().y;
                            ImGui::MarkdownExt(mdH2Pill.c_str(), mdH2Pill.size(), &hCfgDefault);
                            const float yAfterDef = ImGui::GetCursorScreenPos().y;
                            ImGui::PopStyleVar();
                            IMGEE_TEST_CHECK((yAfterDef - yAfter0) >= (yAfter0 - yStart7zzp) + 2.5f);

                            ImGui::End();
                            ImGui::Render();
                            CompleteHeadlessRenderTextures();
                        }

                        // 7zzq. Verify public IsMouseWheelInhibited() / IsMouseWheelControlActive()
                        //       helpers across non-scrollable, scrollable child, AutoDefeat=false,
                        //       and ImGuiWindowFlags_NoScrollWithMouse containers.
                        {
                            const bool savedAutoDefeat = ImGui::GetMouseWheelAutoDefeat();
                            ImGui::SetMouseWheelAutoDefeat(true);

                            bool nonScrollInh = true, nonScrollAct = false;
                            bool scrollChildInh = false, scrollChildAct = true;
                            bool nestedChildInh = false, nestedChildAct = true;
                            bool autoDefeatOffInh = true, autoDefeatOffAct = false;
                            bool noScrollMouseInh = true, noScrollMouseAct = false;

                            // Run 2 frames so ScrollMax.y settles on ImGui v1.84.2 and v1.92.8
                            for (int f = 0; f < 2; ++f) {
                                io.DeltaTime    = 1.0f / 60.0f;
                                io.MousePos     = ImVec2(10.0f, 10.0f);
                                io.MouseDown[0] = false;
                                ImGui::NewFrame();
                                ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                ImGui::SetNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Always);
                                ImGui::Begin("##mw_inhibited_7zzq", nullptr, ImGuiWindowFlags_NoDecoration);

                                // (a) Non-scrollable top-level window
                                nonScrollInh = ImGui::IsMouseWheelInhibited();
                                nonScrollAct = ImGui::IsMouseWheelControlActive();

                                // (b) Scrollable child (ScrollMax.y > 0) + (c) SetMouseWheelAutoDefeat(false)
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18989)
                                ImGui::BeginChild("##mw_scroll_child_7zzq", ImVec2(380.0f, 100.0f), ImGuiChildFlags_None, 0);
#else
                                ImGui::BeginChild("##mw_scroll_child_7zzq", ImVec2(380.0f, 100.0f), false, 0);
#endif
                                ImGui::Dummy(ImVec2(100.0f, 400.0f));
                                if (f == 1) {
                                    IMGEE_TEST_CHECK(ImGui::GetScrollMaxY() > 0.0f);
                                    scrollChildInh = ImGui::IsMouseWheelInhibited();
                                    scrollChildAct = ImGui::IsMouseWheelControlActive();

                                    // Nested non-scrollable child inside scrollable parent still inherits inhibition
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18989)
                                    ImGui::BeginChild("##mw_nested_child_7zzq", ImVec2(300.0f, 40.0f), ImGuiChildFlags_None, 0);
#else
                                    ImGui::BeginChild("##mw_nested_child_7zzq", ImVec2(300.0f, 40.0f), false, 0);
#endif
                                    nestedChildInh = ImGui::IsMouseWheelInhibited();
                                    nestedChildAct = ImGui::IsMouseWheelControlActive();
                                    ImGui::EndChild();

                                    // (c) Disable AutoDefeat -> wheel control active again
                                    ImGui::SetMouseWheelAutoDefeat(false);
                                    autoDefeatOffInh = ImGui::IsMouseWheelInhibited();
                                    autoDefeatOffAct = ImGui::IsMouseWheelControlActive();
                                    ImGui::SetMouseWheelAutoDefeat(true);
                                }
                                ImGui::EndChild();

                                // (d) Scrollable child with ImGuiWindowFlags_NoScrollWithMouse -> NOT inhibited
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18989)
                                ImGui::BeginChild("##mw_noscrollmouse_7zzq", ImVec2(380.0f, 100.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollWithMouse);
#else
                                ImGui::BeginChild("##mw_noscrollmouse_7zzq", ImVec2(380.0f, 100.0f), false, ImGuiWindowFlags_NoScrollWithMouse);
#endif
                                ImGui::Dummy(ImVec2(100.0f, 400.0f));
                                if (f == 1) {
                                    IMGEE_TEST_CHECK(ImGui::GetScrollMaxY() > 0.0f);
                                    noScrollMouseInh = ImGui::IsMouseWheelInhibited();
                                    noScrollMouseAct = ImGui::IsMouseWheelControlActive();
                                }
                                ImGui::EndChild();

                                ImGui::End();
                                ImGui::Render();
                                CompleteHeadlessRenderTextures();
                            }

                            IMGEE_TEST_CHECK(!nonScrollInh && nonScrollAct);
                            IMGEE_TEST_CHECK(scrollChildInh && !scrollChildAct);
                            IMGEE_TEST_CHECK(nestedChildInh && !nestedChildAct);
                            IMGEE_TEST_CHECK(!autoDefeatOffInh && autoDefeatOffAct);
                            IMGEE_TEST_CHECK(!noScrollMouseInh && noScrollMouseAct);

                            ImGui::SetMouseWheelAutoDefeat(savedAutoDefeat);
                        }

                        // 7zzr. Verify v1.8.0 standalone ConfirmDialog modal widget & TrackDirtyPopoverClose
                        //       (widgets/imgui_confirm_dialog.h) across ImGui v1.84.2 & v1.92.8
                        {
#if !defined(IMGUI_CONFIRM_DIALOG_H)
#error "IMGUI_CONFIRM_DIALOG_H must be defined by widgets/imgui_confirm_dialog.h"
#endif
                            auto setEsc7zzr = [&](bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                                io.AddKeyEvent(ImGuiKey_Escape, down);
#else
                                io.KeyMap[ImGuiKey_Escape] = 27;
                                io.KeysDown[27] = down;
#endif
                            };

                            // 1. TrackDirtyPopoverClose transitions (dirty close, clean close, committed on open frame, committed on closed frame)
                            {
                                ImGui::DirtyPopoverGuardState guard;
                                ImGui::ConfirmDialogState cst;

                                // 1a. Open -> closed dirty (uncommitted) => fires once and calls cst.Open()
                                IMGEE_TEST_CHECK(!ImGui::TrackDirtyPopoverClose(false, true, false, guard, cst));
                                IMGEE_TEST_CHECK(!ImGui::TrackDirtyPopoverClose(true,  true, false, guard, cst));
                                IMGEE_TEST_CHECK(!cst.open_requested);
                                IMGEE_TEST_CHECK(ImGui::TrackDirtyPopoverClose(false, true, false, guard, cst));
                                IMGEE_TEST_CHECK(cst.open_requested);
                                // Subsequent closed frame must NOT re-trigger
                                cst.open_requested = false;
                                IMGEE_TEST_CHECK(!ImGui::TrackDirtyPopoverClose(false, true, false, guard, cst));
                                IMGEE_TEST_CHECK(!cst.open_requested);

                                // 1b. Open -> closed clean => does NOT open confirm dialog
                                IMGEE_TEST_CHECK(!ImGui::TrackDirtyPopoverClose(true,  false, false, guard, cst));
                                IMGEE_TEST_CHECK(!ImGui::TrackDirtyPopoverClose(false, false, false, guard, cst));
                                IMGEE_TEST_CHECK(!cst.open_requested);

                                // 1c. Committed on the open frame (Apply + CloseCurrentPopup) => next closed frame must NOT open modal
                                IMGEE_TEST_CHECK(!ImGui::TrackDirtyPopoverClose(true,  true, false, guard, cst));
                                IMGEE_TEST_CHECK(!ImGui::TrackDirtyPopoverClose(true,  true, true,  guard, cst));
                                IMGEE_TEST_CHECK(!ImGui::TrackDirtyPopoverClose(false, true, false, guard, cst));
                                IMGEE_TEST_CHECK(!cst.open_requested);

                                // 1d. Committed on the closed frame itself => must NOT open modal
                                IMGEE_TEST_CHECK(!ImGui::TrackDirtyPopoverClose(true,  true, false, guard, cst));
                                IMGEE_TEST_CHECK(!ImGui::TrackDirtyPopoverClose(false, true, true,  guard, cst));
                                IMGEE_TEST_CHECK(!cst.open_requested);
                            }

                            // 2. MakeConfirmDialog open/close lifecycle + clicking Button 0 (returns 0, closes modal)
                            {
                                const ImGui::ConfirmDialogConfig cfg = ImGui::MakeConfirmDialog(
                                    "Confirm Delete",
                                    "Delete profile <badge amber>test.ini</badge>?",
                                    "Delete",
                                    "Cancel",
                                    ImGui::ConfirmDialogTone::Danger,
                                    ImGui::ConfirmButtonRole::Danger);
                                IMGEE_TEST_CHECK(cfg.buttons.size() == 2);
                                IMGEE_TEST_CHECK(cfg.buttons[0].is_default && !cfg.buttons[0].is_cancel);
                                IMGEE_TEST_CHECK(cfg.buttons[1].is_cancel);

                                ImGui::ConfirmDialogState st7zzr;
                                st7zzr.Open();

                                ImVec2 modalPos(0.0f, 0.0f);
                                ImVec2 modalSize(0.0f, 0.0f);
                                const std::string expectedWinName =
                                    ImGui::ConfirmDialogDetail::BuildModalTitle("##cd_click_7zzr", cfg.title);

                                // Warmup 2 frames so AlwaysAutoResize settles and modalPos/modalSize are valid
                                for (int f = 0; f < 2; ++f) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = ImVec2(10.0f, 10.0f);
                                    io.MouseDown[0] = false;
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(720.0f, 480.0f), ImGuiCond_Always);
                                    ImGui::Begin("##cd_host_7zzr", nullptr, ImGuiWindowFlags_NoDecoration);
                                    const int r = ImGui::DrawConfirmDialog("##cd_click_7zzr", cfg, st7zzr);
                                    IMGEE_TEST_CHECK(r == -1);
                                    IMGEE_TEST_CHECK(st7zzr.is_open);
                                    if (ImGuiWindow* mw = ImGui::FindWindowByName(expectedWinName.c_str())) {
                                        modalPos  = mw->Pos;
                                        modalSize = mw->Size;
                                    }
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                                IMGEE_TEST_CHECK(modalSize.x >= 200.0f && modalSize.y >= 60.0f);

                                // Click Button 0 (left half of bottom button row)
                                const ImVec2 btn0Center(
                                    modalPos.x + modalSize.x * 0.28f,
                                    modalPos.y + modalSize.y - ImGui::GetStyle().WindowPadding.y - ImGui::GetFrameHeight() * 0.5f);
                                int clickRes = -1;
                                for (int step = 0; step < 3; ++step) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = btn0Center;
                                    io.MouseDown[0] = (step == 1);
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(720.0f, 480.0f), ImGuiCond_Always);
                                    ImGui::Begin("##cd_host_7zzr", nullptr, ImGuiWindowFlags_NoDecoration);
                                    const int r = ImGui::DrawConfirmDialog("##cd_click_7zzr", cfg, st7zzr);
                                    if (step == 0) {
                                        IMGEE_TEST_CHECK(ImGui::GetMouseCursor() == ImGuiMouseCursor_Hand);
                                    }
                                    if (r != -1) clickRes = r;
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                                IMGEE_TEST_CHECK(clickRes == 0);
                                IMGEE_TEST_CHECK(st7zzr.last_result == 0);
                                IMGEE_TEST_CHECK(!st7zzr.is_open);
                            }

                            // 3. Escape key returns is_cancel button index (1) when a cancel button exists
                            {
                                const ImGui::ConfirmDialogConfig cfg = ImGui::MakeConfirmDialog(
                                    "Esc Cancel Index", "Body text.", "OK", "Cancel");
                                ImGui::ConfirmDialogState stEsc;
                                stEsc.Open();
                                int escRes = -1;
                                for (int f = 0; f < 3; ++f) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = ImVec2(10.0f, 10.0f);
                                    io.MouseDown[0] = false;
                                    setEsc7zzr(f == 1);
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(720.0f, 480.0f), ImGuiCond_Always);
                                    ImGui::Begin("##cd_host_esc1_7zzr", nullptr, ImGuiWindowFlags_NoDecoration);
                                    const int r = ImGui::DrawConfirmDialog("##cd_esc1_7zzr", cfg, stEsc);
                                    if (r != -1) escRes = r;
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                                setEsc7zzr(false);
                                IMGEE_TEST_CHECK(escRes == 1);
                                IMGEE_TEST_CHECK(stEsc.last_result == 1);
                                IMGEE_TEST_CHECK(!stEsc.is_open);
                            }

                            // 4. Escape key returns -2 when allow_escape_cancel==true and NO button has is_cancel==true;
                            //    plus multi-row BLU-fx 5-button layout, dont_ask_again checkbox, and state.Close()
                            {
                                ImGui::ConfirmDialogConfig cfgNoCancel;
                                cfgNoCancel.title                = "Multi-Row Modal";
                                cfgNoCancel.heading              = "Save Adjustments?";
                                cfgNoCancel.body                 = "Profile <badge emerald>daylight.ini</badge> has unsaved edits.";
                                cfgNoCancel.tone                 = ImGui::ConfirmDialogTone::Warning;
                                cfgNoCancel.use_markdown         = true;
                                cfgNoCancel.allow_escape_cancel  = true;
                                cfgNoCancel.dont_ask_again_label = "Don't ask again";
                                cfgNoCancel.buttons = {
                                    { "Save & Close", "check", "Save now.",  ImGui::ConfirmButtonRole::Primary,   0, true,  false },
                                    { "Save As...",   "plus",  "Save copy.", ImGui::ConfirmButtonRole::Secondary, 0, false, false },
                                    { "Keep",         "info",  "Keep live.", ImGui::ConfirmButtonRole::Secondary, 1, false, false },
                                    { "Revert",       "cross", "Revert.",    ImGui::ConfirmButtonRole::Danger,    1, false, false },
                                    { "Later",        "undo",  "Stay open.", ImGui::ConfirmButtonRole::Neutral,   2, false, false }
                                };

                                ImGui::ConfirmDialogState stEsc2;
                                stEsc2.dont_ask_again = true;
                                stEsc2.Open();
                                int escRes2 = -1;
                                for (int f = 0; f < 3; ++f) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = ImVec2(10.0f, 10.0f);
                                    io.MouseDown[0] = false;
                                    setEsc7zzr(f == 1);
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(720.0f, 480.0f), ImGuiCond_Always);
                                    ImGui::Begin("##cd_host_esc2_7zzr", nullptr, ImGuiWindowFlags_NoDecoration);
                                    const int r = ImGui::DrawConfirmDialog("##cd_esc2_7zzr", cfgNoCancel, stEsc2);
                                    if (r != -1) escRes2 = r;
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                                setEsc7zzr(false);
                                IMGEE_TEST_CHECK(escRes2 == -2);
                                IMGEE_TEST_CHECK(stEsc2.last_result == -2);
                                IMGEE_TEST_CHECK(!stEsc2.is_open);
                                IMGEE_TEST_CHECK(stEsc2.dont_ask_again);

                                // 5. allow_escape_cancel == false ignores Esc, and state.Close() closes cleanly
                                cfgNoCancel.allow_escape_cancel = false;
                                stEsc2.Open();
                                for (int f = 0; f < 3; ++f) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = ImVec2(10.0f, 10.0f);
                                    io.MouseDown[0] = false;
                                    setEsc7zzr(f == 1);
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(720.0f, 480.0f), ImGuiCond_Always);
                                    ImGui::Begin("##cd_host_esc3_7zzr", nullptr, ImGuiWindowFlags_NoDecoration);
                                    const int r = ImGui::DrawConfirmDialog("##cd_esc3_7zzr", cfgNoCancel, stEsc2);
                                    IMGEE_TEST_CHECK(r == -1);
                                    IMGEE_TEST_CHECK(stEsc2.is_open);
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                                setEsc7zzr(false);

                                // Programmatic state.Close() closes modal on next DrawConfirmDialog()
                                stEsc2.Close();
                                for (int f = 0; f < 2; ++f) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = ImVec2(10.0f, 10.0f);
                                    io.MouseDown[0] = false;
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(720.0f, 480.0f), ImGuiCond_Always);
                                    ImGui::Begin("##cd_host_esc3_7zzr", nullptr, ImGuiWindowFlags_NoDecoration);
                                    const int r = ImGui::DrawConfirmDialog("##cd_esc3_7zzr", cfgNoCancel, stEsc2);
                                    IMGEE_TEST_CHECK(r == -1);
                                    IMGEE_TEST_CHECK(!stEsc2.is_open);
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                            }
                        }

                        // 7zzs. Verify v1.8.0 InfoCard foundation, 3-preset palettes, filleted folder-tab header,
                        //       and explicit-lifecycle interactive InfoBox (extensions/TimedTooltip/imgui_tooltip_ext.h)
                        {
#if !defined(IMGEE_INFOCARD_DEFINED) || !defined(IMGEE_INFOBOX_DEFINED)
#error "IMGEE_INFOCARD_DEFINED and IMGEE_INFOBOX_DEFINED must be defined by imgui_tooltip_ext.h"
#endif
                            auto setEsc7zzs = [&](bool down) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 18700)
                                io.AddKeyEvent(ImGuiKey_Escape, down);
#else
                                io.KeyMap[ImGuiKey_Escape] = 27;
                                io.KeysDown[27] = down;
#endif
                            };

                            // 1. All 3 InfoCardPreset palettes + Custom preservation + ApplyInfoCardPreset / FromPreset
                            {
                                const ImGui::TimedTooltip::TooltipConfig sticky =
                                    ImGui::TimedTooltip::TooltipConfig::FromPreset(ImGui::InfoCardPreset::StickyNote);
                                const ImGui::TimedTooltip::TooltipConfig infoNote =
                                    ImGui::TimedTooltip::TooltipConfig::FromPreset(ImGui::InfoCardPreset::InfoNote);
                                const ImGui::TimedTooltip::TooltipConfig ideDark =
                                    ImGui::TimedTooltip::TooltipConfig::FromPreset(ImGui::InfoCardPreset::IdeInspector);

                                IMGEE_TEST_CHECK(sticky.bg_color.x > 0.95f && sticky.bg_color.y > 0.90f && sticky.bg_color.z < 0.70f);
                                IMGEE_TEST_CHECK(infoNote.bg_color.z > infoNote.bg_color.x && infoNote.bg_color.x > 0.85f);
                                IMGEE_TEST_CHECK(infoNote.text_color.x < 0.20f); // Dark ink on light InfoNote
                                IMGEE_TEST_CHECK(ideDark.bg_color.x < 0.20f && ideDark.bg_color.z < 0.30f);
                                IMGEE_TEST_CHECK(ideDark.text_color.x > 0.85f);  // Light ink on dark IdeInspector

                                ImGui::TimedTooltip::TooltipConfig customCfg;
                                customCfg.bg_color = ImVec4(0.42f, 0.17f, 0.63f, 1.0f);
                                ImGui::ApplyInfoCardPreset(customCfg, ImGui::InfoCardPreset::Custom);
                                IMGEE_TEST_CHECK(std::fabs(customCfg.bg_color.x - 0.42f) < 0.001f);
                                ImGui::ApplyInfoCardPreset(customCfg, ImGui::InfoCardPreset::InfoNote);
                                IMGEE_TEST_CHECK(std::fabs(customCfg.bg_color.x - infoNote.bg_color.x) < 0.001f);
                            }

                            // 2. Filleted Folder-Tab Header height/width reservation + zero-jump Frame-1 offscreen measurement
                            {
                                ImGui::InfoCardStyle plainStyle = ImGui::InfoCardStyle::FromPreset(ImGui::InfoCardPreset::InfoNote);
                                ImGui::InfoCardStyle tabStyle   = plainStyle;
                                tabStyle.header.badge_text           = "S";
                                tabStyle.header.icon_name            = "gear";
                                tabStyle.header.title                = "very_long_cockpit_script_name.lua";
                                tabStyle.header.right_status_badge   = "WINDOW HIDDEN";
                                tabStyle.header.right_status_subtext = "Hidden by script";
                                IMGEE_TEST_CHECK(!plainStyle.header.HasContent());
                                IMGEE_TEST_CHECK(tabStyle.header.HasContent());

                                ImGui::InfoCardState plainSt;
                                ImGui::InfoCardState tabSt;
                                const ImVec2 bottomRightAnchor(io.DisplaySize.x - 30.0f, io.DisplaySize.y - 24.0f);

                                for (int f = 0; f < 3; ++f) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = ImVec2(10.0f, 10.0f);
                                    io.MouseDown[0] = false;
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(320.0f, 200.0f), ImGuiCond_Always);
                                    ImGui::Begin("##ic_hdr_host_7zzs", nullptr, ImGuiWindowFlags_NoDecoration);

                                    if (ImGui::BeginInfoCard("##ic_plain_7zzs", bottomRightAnchor, bottomRightAnchor, plainStyle, plainSt)) {
                                        ImGui::TextUnformatted("Short body line.");
                                        ImGui::EndInfoCard(plainSt);
                                    }
                                    if (ImGui::BeginInfoCard("##ic_tab_7zzs", bottomRightAnchor, bottomRightAnchor, tabStyle, tabSt)) {
                                        ImGui::TextUnformatted("Short body line.");
                                        ImGui::EndInfoCard(tabSt);
                                    }
                                    if (f == 0) {
                                        // Frame 1 offscreen zero-jump measure ran at (-10000, -10000) and captured real size
                                        IMGEE_TEST_CHECK(tabSt.did_offscreen_measure);
                                        IMGEE_TEST_CHECK(tabSt.last_size.x > 160.0f && tabSt.last_size.y > 40.0f);
                                    }
                                    if (f == 1) {
                                        // Frame 2 opens directly in the final edge-flipped position (zero 1-frame jump!)
                                        IMGEE_TEST_CHECK(!tabSt.did_offscreen_measure);
                                        IMGEE_TEST_CHECK(tabSt.last_window_pos.x >= 8.0f && tabSt.last_window_pos.y >= 8.0f);
                                        IMGEE_TEST_CHECK(tabSt.last_window_pos.y + tabSt.last_size.y <= io.DisplaySize.y - 4.0f);
                                        IMGEE_TEST_CHECK(tabSt.last_window_pos.x + tabSt.last_size.x <= io.DisplaySize.x - 4.0f);
                                    }

                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }

                                // Folder-tab header expands both card height and minimum width cleanly
                                IMGEE_TEST_CHECK(tabSt.last_size.y >= plainSt.last_size.y + 16.0f);
                                IMGEE_TEST_CHECK(tabSt.last_size.x >= plainSt.last_size.x + 120.0f);
                            }

                            // 3. Theme-aware default InfoBox preset + full explicit lifecycle:
                            //    open on click (no same-frame self-dismiss), click inside stays open,
                            //    [X] close button click closes, Esc closes, outside-click closes, ShowInfoBoxMD works!
                            {
                                const ImGuiStyle savedStyle7zzs = ImGui::GetStyle();
                                ImGui::StyleColorsPaperLight();
                                const ImGui::InfoCardStyle lightAuto =
                                    ImGui::InfoBoxDetail::BuildCardStyleFromInfoBox(ImGui::InfoBoxConfig(), 1.0f);
                                IMGEE_TEST_CHECK(ImGui::InfoCardDetail::IsColorLight(lightAuto.bg_color));

                                ImGui::StyleColorsCharcoal();
                                const ImGui::InfoCardStyle darkAuto =
                                    ImGui::InfoBoxDetail::BuildCardStyleFromInfoBox(ImGui::InfoBoxConfig(), 1.0f);
                                IMGEE_TEST_CHECK(!ImGui::InfoCardDetail::IsColorLight(darkAuto.bg_color));

                                // 3a. ShowInfoBoxMD auto-anchored to previous item: same-frame click does NOT dismiss,
                                //     inside-card click keeps open, and [X] close button click dismisses!
                                bool boxOpen = true;
                                ImGui::InfoBoxConfig ibCfg = ImGui::InfoBoxConfig::FromPreset(ImGui::InfoCardPreset::InfoNote);
                                ibCfg.header.title              = "Inspector Card";
                                ibCfg.header.badge_text         = "DOC";
                                ibCfg.header.right_status_badge = "PINNED";
                                ibCfg.show_close_button         = true;
                                ibCfg.dismiss_on_outside_click  = true;
                                ibCfg.dismiss_on_escape         = true;
                                ibCfg.interactive               = true;

                                const char* mdBody =
                                    "Rich **Markdown** inside `InfoBox` with <badge emerald>OK</badge>.\n\n"
                                    "```lua\nlogMsg(\"hello infobox\")\n```";

                                ImVec2 ibPos(0.0f, 0.0f);
                                ImVec2 ibSize(0.0f, 0.0f);
                                char ibWinName[36] = {};

                                // Frame 0 (opening frame WITH MouseDown[0]=true outside card) -> must stay open!
                                {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = ImVec2(10.0f, 10.0f);
                                    io.MouseDown[0] = true;
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(640.0f, 440.0f), ImGuiCond_Always);
                                    ImGui::Begin("##ib_host_7zzs", nullptr, ImGuiWindowFlags_NoDecoration);
                                    const ImGuiID ibWinHash = ImGui::GetID("##ib_md_7zzs");
                                    snprintf(ibWinName, sizeof(ibWinName), "##IB_%08X", static_cast<unsigned int>(ibWinHash));
                                    ImGui::Dummy(ImVec2(120.0f, 22.0f));
                                    const bool shown = ImGui::ShowInfoBoxMD("##ib_md_7zzs", &boxOpen, mdBody, ibCfg);
                                    IMGEE_TEST_CHECK(shown);
                                    IMGEE_TEST_CHECK(boxOpen);
                                    if (ImGuiWindow* w = ImGui::FindWindowByName(ibWinName)) {
                                        ibPos  = w->Pos;
                                        ibSize = w->Size;
                                    }
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                                IMGEE_TEST_CHECK(ibPos.x > 0.0f && ibPos.y > 0.0f); // Frame-1 premeasured: never offscreen!

                                // Frame 1 (release mouse) + Frame 2 & 3 (click INSIDE card body -> stays open!)
                                for (int step = 0; step < 3; ++step) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = (step == 0) ? ImVec2(10.0f, 10.0f)
                                                                  : ImVec2(ibPos.x + ibSize.x * 0.5f, ibPos.y + ibSize.y * 0.7f);
                                    io.MouseDown[0] = (step == 1);
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(640.0f, 440.0f), ImGuiCond_Always);
                                    ImGui::Begin("##ib_host_7zzs", nullptr, ImGuiWindowFlags_NoDecoration);
                                    ImGui::Dummy(ImVec2(120.0f, 22.0f));
                                    ImGui::ShowInfoBoxMD("##ib_md_7zzs", &boxOpen, mdBody, ibCfg);
                                    if (ImGuiWindow* w = ImGui::FindWindowByName(ibWinName)) {
                                        ibPos  = w->Pos;
                                        ibSize = w->Size;
                                    }
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                                IMGEE_TEST_CHECK(boxOpen);
                                IMGEE_TEST_CHECK(ibSize.x >= 180.0f && ibSize.y >= 60.0f);

                                // Click top-right [X] close button -> Hand cursor on hover & closes boxOpen!
                                const ImVec2 closeBtnCenter(
                                    ibPos.x + ibSize.x - ibCfg.padding.x - 9.0f,
                                    ibPos.y + ibCfg.padding.y + 9.0f);
                                for (int step = 0; step < 3; ++step) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = closeBtnCenter;
                                    io.MouseDown[0] = (step == 1);
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(640.0f, 440.0f), ImGuiCond_Always);
                                    ImGui::Begin("##ib_host_7zzs", nullptr, ImGuiWindowFlags_NoDecoration);
                                    ImGui::Dummy(ImVec2(120.0f, 22.0f));
                                    ImGui::ShowInfoBoxMD("##ib_md_7zzs", &boxOpen, mdBody, ibCfg);
                                    if (step == 0) {
                                        IMGEE_TEST_CHECK(ImGui::GetMouseCursor() == ImGuiMouseCursor_Hand);
                                    }
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                                IMGEE_TEST_CHECK(!boxOpen);

                                // 3b. Escape dismisses an open BeginInfoBox
                                boxOpen = true;
                                for (int f = 0; f < 3; ++f) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = ImVec2(10.0f, 10.0f);
                                    io.MouseDown[0] = false;
                                    setEsc7zzs(f == 1);
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(640.0f, 440.0f), ImGuiCond_Always);
                                    ImGui::Begin("##ib_host_esc_7zzs", nullptr, ImGuiWindowFlags_NoDecoration);
                                    if (ImGui::BeginInfoBox("##ib_esc_7zzs", &boxOpen, ImVec2(80.0f, 80.0f), ImVec2(200.0f, 100.0f), ibCfg)) {
                                        ImGui::TextUnformatted("Press Esc to dismiss.");
                                        ImGui::EndInfoBox();
                                    }
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                                setEsc7zzs(false);
                                IMGEE_TEST_CHECK(!boxOpen);

                                // 3c. Outside click dismisses an open BeginInfoBox (after Frame-1 offscreen settle)
                                boxOpen = true;
                                for (int f = 0; f < 4; ++f) {
                                    io.DeltaTime    = 1.0f / 60.0f;
                                    io.MousePos     = ImVec2(5.0f, 5.0f);
                                    io.MouseDown[0] = (f == 2);
                                    ImGui::NewFrame();
                                    ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                    ImGui::SetNextWindowSize(ImVec2(640.0f, 440.0f), ImGuiCond_Always);
                                    ImGui::Begin("##ib_host_out_7zzs", nullptr, ImGuiWindowFlags_NoDecoration);
                                    if (ImGui::BeginInfoBox("##ib_out_7zzs", &boxOpen, ImVec2(120.0f, 120.0f), ImVec2(240.0f, 140.0f), ibCfg)) {
                                        ImGui::TextUnformatted("Click outside to dismiss.");
                                        ImGui::EndInfoBox();
                                    }
                                    ImGui::End();
                                    ImGui::Render();
                                    CompleteHeadlessRenderTextures();
                                }
                                IMGEE_TEST_CHECK(!boxOpen);

                                ImGui::GetStyle() = savedStyle7zzs;
                            }

                            // 7zzt. v1.8.0 Hotfix Regressions:
                            //   (1) Interactive BeginInfoBox over parent BeginChild wins hit-test & [X] closes cleanly
                            //   (2) Clicking anchor toggle button skips MouseDown outside-click close & toggles off on MouseUp
                            //   (3) Custom BeginInfoBox with default_wrap_width wraps cleanly on Frame 0 (zero Frame-1 flash)
                            //   (4) ToastConfig::pause_all_on_hover freezes TTL & fade-out alpha across stacked toasts
                            {
                                ImGuiStyle savedStyle7zzt = ImGui::GetStyle();
                                ImGui::StyleColorsDark();

                                // 1. Interactive BeginInfoBox over overlapping parent BeginChild panel
                                {
                                    ImGui::InfoBoxConfig zCfg;
                                    zCfg.header.title      = "Overlay InfoBox";
                                    zCfg.show_close_button = true;
                                    zCfg.interactive       = true;

                                    bool boxOpen = true;
                                    int  behindChildClicks = 0;
                                    ImVec2 cardPos(0.0f, 0.0f);
                                    ImVec2 cardSize(0.0f, 0.0f);
                                    ImVec2 childBtnCenter(200.0f, 200.0f);

                                    // Phase A: Open once (creates ##IB window), close, then click inside host BeginChild
                                    // so HostWindow + BeginChild move AFTER ##IB in g.Windows (reproducing the click-through bug!).
                                    for (int f = 0; f < 6; ++f) {
                                        io.DeltaTime = 1.0f / 60.0f;
                                        if (f == 2) boxOpen = false;
                                        io.MousePos     = (f >= 3 && f <= 4) ? childBtnCenter : ImVec2(10.0f, 10.0f);
                                        io.MouseDown[0] = (f == 3);
                                        ImGui::NewFrame();
                                        ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                        ImGui::SetNextWindowSize(ImVec2(620.0f, 420.0f), ImGuiCond_Always);
                                        ImGui::Begin("##ib_host_zorder_7zzt", nullptr, ImGuiWindowFlags_NoDecoration);
                                        ImGui::BeginChild("##ib_tab_child_7zzt", ImVec2(560.0f, 360.0f));
                                        if (ImGui::Button("BehindChildBtn##7zzt", ImVec2(520.0f, 320.0f))) {
                                            ++behindChildClicks;
                                        }
                                        childBtnCenter = ImVec2(
                                            (ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x) * 0.5f,
                                            (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
                                        ImGui::EndChild();
                                        if (ImGui::BeginInfoBox("##ib_zorder_7zzt", &boxOpen,
                                                                ImVec2(80.0f, 60.0f), ImVec2(200.0f, 84.0f), zCfg)) {
                                            ImGui::TextUnformatted("Interactive InfoBox rendered above BeginChild.");
                                            ImGui::EndInfoBox();
                                        }
                                        ImGui::End();
                                        ImGui::Render();
                                        CompleteHeadlessRenderTextures();
                                    }
                                    IMGEE_TEST_CHECK(behindChildClicks == 1);

                                    // Phase B: Re-open InfoBox directly over BeginChild, then click [X] on InfoBox.
                                    // Must close InfoBox cleanly WITHOUT clicking through to BehindChildBtn!
                                    boxOpen = true;
                                    behindChildClicks = 0;
                                    ImVec2 closeClickPt(0.0f, 0.0f);
                                    for (int f = 0; f < 6; ++f) {
                                        io.DeltaTime = 1.0f / 60.0f;
                                        if (f < 3) {
                                            io.MousePos     = ImVec2(10.0f, 10.0f);
                                            io.MouseDown[0] = false;
                                        } else {
                                            io.MousePos     = closeClickPt;
                                            io.MouseDown[0] = (f == 4);
                                        }
                                        ImGui::NewFrame();
                                        ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                        ImGui::SetNextWindowSize(ImVec2(620.0f, 420.0f), ImGuiCond_Always);
                                        ImGui::Begin("##ib_host_zorder_7zzt", nullptr, ImGuiWindowFlags_NoDecoration);
                                        ImGui::BeginChild("##ib_tab_child_7zzt", ImVec2(560.0f, 360.0f));
                                        if (ImGui::Button("BehindChildBtn##7zzt", ImVec2(520.0f, 320.0f))) {
                                            ++behindChildClicks;
                                        }
                                        ImGui::EndChild();
                                        if (ImGui::BeginInfoBox("##ib_zorder_7zzt", &boxOpen,
                                                                ImVec2(80.0f, 60.0f), ImVec2(200.0f, 84.0f), zCfg)) {
                                            if (f == 2) {
                                                cardPos  = ImGui::GetWindowPos();
                                                cardSize = ImGui::GetWindowSize();
                                                const ImVec2 wpad = ImGui::GetStyle().WindowPadding;
                                                const float closeEst = (std::max)(16.0f, ImGui::GetFontSize() * 1.15f);
                                                closeClickPt = ImVec2(
                                                    cardPos.x + cardSize.x - wpad.x - closeEst * 0.5f,
                                                    cardPos.y + wpad.y + closeEst * 0.5f);
                                            }
                                            ImGui::TextUnformatted("Interactive InfoBox rendered above BeginChild.");
                                            ImGui::EndInfoBox();
                                        }
                                        ImGui::End();
                                        ImGui::Render();
                                        CompleteHeadlessRenderTextures();
                                    }
                                    IMGEE_TEST_CHECK(cardPos.x >= 40.0f && cardSize.x > 100.0f);
                                    IMGEE_TEST_CHECK(!boxOpen);
                                    IMGEE_TEST_CHECK(behindChildClicks == 0);
                                }

                                // 2. Clicking anchor toggle button closes InfoBox on MouseUp without re-opening
                                {
                                    ImGui::InfoBoxConfig togCfg;
                                    togCfg.header.title             = "Toggle Check";
                                    togCfg.dismiss_on_outside_click = true;
                                    bool toggleOpen = true;
                                    ImVec2 anchorMin(0.0f, 0.0f);
                                    ImVec2 anchorMax(0.0f, 0.0f);
                                    bool openAfterMouseDown = false;
                                    bool openAfterMouseUp   = true;

                                    for (int f = 0; f < 6; ++f) {
                                        io.DeltaTime = 1.0f / 60.0f;
                                        const ImVec2 anchorCtr((anchorMin.x + anchorMax.x) * 0.5f,
                                                               (anchorMin.y + anchorMax.y) * 0.5f);
                                        if (f < 2) {
                                            io.MousePos     = ImVec2(10.0f, 10.0f);
                                            io.MouseDown[0] = false;
                                        } else if (f == 2) {
                                            io.MousePos     = anchorCtr;
                                            io.MouseDown[0] = false;
                                        } else if (f == 3) {
                                            io.MousePos     = anchorCtr;
                                            io.MouseDown[0] = true;  // MouseDown inside anchor: EndInfoBox must NOT close yet
                                        } else {
                                            io.MousePos     = anchorCtr;
                                            io.MouseDown[0] = false; // MouseUp: Button() toggles toggleOpen -> false
                                        }
                                        ImGui::NewFrame();
                                        ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                        ImGui::SetNextWindowSize(ImVec2(620.0f, 420.0f), ImGuiCond_Always);
                                        ImGui::Begin("##ib_host_toggle_7zzt", nullptr, ImGuiWindowFlags_NoDecoration);
                                        if (ImGui::Button("ToggleInfoBox##7zzt", ImVec2(140.0f, 28.0f))) {
                                            toggleOpen = !toggleOpen;
                                        }
                                        anchorMin = ImGui::GetItemRectMin();
                                        anchorMax = ImGui::GetItemRectMax();
                                        if (ImGui::BeginInfoBox("##ib_toggle_7zzt", &toggleOpen, anchorMin, anchorMax, togCfg)) {
                                            ImGui::TextUnformatted("Click anchor button again to close cleanly.");
                                            ImGui::EndInfoBox();
                                        }
                                        ImGui::End();
                                        ImGui::Render();
                                        CompleteHeadlessRenderTextures();
                                        if (f == 3) openAfterMouseDown = toggleOpen;
                                        if (f == 4) openAfterMouseUp   = toggleOpen;
                                    }
                                    IMGEE_TEST_CHECK(openAfterMouseDown);
                                    IMGEE_TEST_CHECK(!openAfterMouseUp);
                                    IMGEE_TEST_CHECK(!toggleOpen);
                                }

                                // 3. Custom BeginInfoBox with default_wrap_width wraps cleanly on Frame 0 (zero Frame-1 flash)
                                {
                                    ImGui::InfoBoxConfig wrapCfg;
                                    wrapCfg.header.title       = "Custom Wrapped Body";
                                    wrapCfg.show_close_button  = true;
                                    wrapCfg.default_wrap_width = 320.0f;
                                    wrapCfg.min_wrap_width     = 180.0f;
                                    wrapCfg.max_wrap_width     = 480.0f;

                                    const std::string customMd =
                                        "A detailed multi-sentence custom InfoBox description explaining approach runway "
                                        "minimums, glideslope alerts, and flaps verification across the full flight envelope.\n\n"
                                        "<!-- table: borderless noheader -->\n"
                                        "| Key | Value |\n"
                                        "|---|---|\n"
                                        "| **Runway** | KSFO 28R (11,870 ft) |\n"
                                        "| **Alerts** | Approach, On-Runway, Flaps |\n";

                                    bool wrapOpen = true;
                                    ImVec2 pos0(0.0f, 0.0f), pos1(0.0f, 0.0f);
                                    ImVec2 size1(0.0f, 0.0f), size2(0.0f, 0.0f);

                                    for (int f = 0; f < 3; ++f) {
                                        io.DeltaTime    = 1.0f / 60.0f;
                                        io.MousePos     = ImVec2(10.0f, 10.0f);
                                        io.MouseDown[0] = false;
                                        ImGui::NewFrame();
                                        ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                        ImGui::SetNextWindowSize(ImVec2(640.0f, 440.0f), ImGuiCond_Always);
                                        ImGui::Begin("##ib_host_wrap_7zzt", nullptr, ImGuiWindowFlags_NoDecoration);
                                        if (ImGui::BeginInfoBox("##ib_wrap_7zzt", &wrapOpen,
                                                                ImVec2(60.0f, 60.0f), ImVec2(180.0f, 84.0f), wrapCfg)) {
                                            if (f == 0) {
                                                pos0 = ImGui::GetWindowPos();
                                            } else if (f == 1) {
                                                pos1  = ImGui::GetWindowPos();
                                                size1 = ImGui::GetWindowSize();
                                            } else if (f == 2) {
                                                size2 = ImGui::GetWindowSize();
                                            }
                                            ImGui::Markdown::TextWrapped(customMd);
                                            ImGui::Button("Acknowledge##7zzt");
                                            ImGui::EndInfoBox();
                                        }
                                        ImGui::End();
                                        ImGui::Render();
                                        CompleteHeadlessRenderTextures();
                                    }
                                    IMGEE_TEST_CHECK(pos0.x < -1000.0f);
                                    IMGEE_TEST_CHECK(pos1.x >= 0.0f && pos1.y >= 0.0f);
                                    IMGEE_TEST_CHECK(size1.x >= 180.0f && size1.x <= 380.0f);
                                    IMGEE_TEST_CHECK(size1.y >= 60.0f  && size1.y < 320.0f);
                                    IMGEE_TEST_CHECK(std::fabs(size1.x - size2.x) <= 2.0f);
                                    IMGEE_TEST_CHECK(std::fabs(size1.y - size2.y) <= 2.0f);

                                    // Close for 1 frame, then re-open and verify Frame 1 still has zero height flash
                                    wrapOpen = false;
                                    ImVec2 reopenSize1(0.0f, 0.0f);
                                    for (int f = 0; f < 4; ++f) {
                                        if (f == 1) wrapOpen = true;
                                        io.DeltaTime    = 1.0f / 60.0f;
                                        io.MousePos     = ImVec2(10.0f, 10.0f);
                                        io.MouseDown[0] = false;
                                        ImGui::NewFrame();
                                        ImGui::SetNextWindowPos(ImVec2(40.0f, 40.0f), ImGuiCond_Always);
                                        ImGui::SetNextWindowSize(ImVec2(640.0f, 440.0f), ImGuiCond_Always);
                                        ImGui::Begin("##ib_host_wrap_7zzt", nullptr, ImGuiWindowFlags_NoDecoration);
                                        if (ImGui::BeginInfoBox("##ib_wrap_7zzt", &wrapOpen,
                                                                ImVec2(60.0f, 60.0f), ImVec2(180.0f, 84.0f), wrapCfg)) {
                                            if (f == 2) {
                                                reopenSize1 = ImGui::GetWindowSize();
                                            }
                                            ImGui::Markdown::TextWrapped(customMd);
                                            ImGui::Button("Acknowledge##7zzt");
                                            ImGui::EndInfoBox();
                                        }
                                        ImGui::End();
                                        ImGui::Render();
                                        CompleteHeadlessRenderTextures();
                                    }
                                    IMGEE_TEST_CHECK(std::fabs(reopenSize1.y - size2.y) <= 2.0f);
                                }

                                // 4. ToastConfig::pause_all_on_hover freezes TTL & fade-out alpha across stacked toasts
                                {
                                    ImGui::ToastManager tm7zzt;
                                    ImGui::ToastConfig tcfg7zzt;
                                    tcfg7zzt.max_visible        = 3;
                                    tcfg7zzt.fade_in_sec        = 0.0f;
                                    tcfg7zzt.fade_out_sec       = 0.50f;
                                    tcfg7zzt.pause_all_on_hover = true;

                                    for (int idx7 = 0; idx7 < 3; ++idx7) {
                                        ImGui::ToastRequest req7;
                                        req7.title          = std::string("Stack Alert ") + std::to_string(idx7);
                                        req7.body           = "Stacked alert body text.";
                                        req7.duration_sec   = 2.0f;
                                        req7.pause_on_hover = true;
                                        tm7zzt.Post(req7, 100.0);
                                    }
                                    IMGEE_TEST_CHECK(tm7zzt.ActiveCount(100.0) == 3);

                                    std::vector<ImVec4> hitRects7zzt;
                                    const ImVec2 winOrigin7zzt(50.0f, 50.0f);
                                    auto renderToastFrame7zzt = [&](double nowSec, const ImVec2& mousePos, int* outMaxAlphaCard2) {
                                        io.DeltaTime    = 1.0f / 60.0f;
                                        io.MousePos     = mousePos;
                                        io.MouseDown[0] = false;
                                        ImGui::NewFrame();
                                        ImGui::SetNextWindowPos(winOrigin7zzt, ImGuiCond_Always);
                                        ImGui::SetNextWindowSize(ImVec2(520.0f, 420.0f), ImGuiCond_Always);
                                        ImGui::Begin("##toast_stack_7zzt", nullptr, ImGuiWindowFlags_NoDecoration);
                                        ImDrawList* dl7 = ImGui::GetWindowDrawList();
                                        const int vtxBefore = dl7->VtxBuffer.Size;
                                        tm7zzt.Render(tcfg7zzt, nowSec, &hitRects7zzt);
                                        if (outMaxAlphaCard2 && hitRects7zzt.size() >= 3) {
                                            const ImVec4& r2 = hitRects7zzt[2];
                                            const float rx0 = winOrigin7zzt.x + r2.x;
                                            const float ry0 = winOrigin7zzt.y + r2.y;
                                            const float rx1 = winOrigin7zzt.x + r2.z;
                                            const float ry1 = winOrigin7zzt.y + r2.w;
                                            int maxA = 0;
                                            for (int vIdx = vtxBefore; vIdx < dl7->VtxBuffer.Size; ++vIdx) {
                                                const ImDrawVert& dv = dl7->VtxBuffer[vIdx];
                                                if (dv.pos.x >= rx0 && dv.pos.x <= rx1 && dv.pos.y >= ry0 && dv.pos.y <= ry1) {
                                                    const int aVal = static_cast<int>((dv.col >> IM_COL32_A_SHIFT) & 0xFFu);
                                                    if (aVal > maxA) maxA = aVal;
                                                }
                                            }
                                            *outMaxAlphaCard2 = maxA;
                                        }
                                        ImGui::End();
                                        ImGui::Render();
                                        CompleteHeadlessRenderTextures();
                                    };

                                    // Frame 0 (t=100.0): establish hit rects with pointer away
                                    renderToastFrame7zzt(100.0, ImVec2(5.0f, 5.0f), nullptr);
                                    IMGEE_TEST_CHECK(hitRects7zzt.size() == 3);
                                    const ImVec2 card0Hover7zzt(
                                        winOrigin7zzt.x + (hitRects7zzt[0].x + hitRects7zzt[0].z) * 0.5f,
                                        winOrigin7zzt.y + (hitRects7zzt[0].y + hitRects7zzt[0].w) * 0.5f);

                                    // Frame 1 (t=101.7): enter fade_out window (rem=0.30s < 0.50s) and hover Toast 0
                                    renderToastFrame7zzt(101.7, card0Hover7zzt, nullptr);
                                    IMGEE_TEST_CHECK(tm7zzt.ActiveCount(101.7) == 3);

                                    // Advance well past 2.0s TTL while hovering Toast 0: all 3 stay alive & full alpha (255)
                                    int maxAlphaCard2Paused = 0;
                                    renderToastFrame7zzt(102.5, card0Hover7zzt, &maxAlphaCard2Paused);
                                    renderToastFrame7zzt(104.0, card0Hover7zzt, &maxAlphaCard2Paused);
                                    renderToastFrame7zzt(105.0, card0Hover7zzt, &maxAlphaCard2Paused);
                                    IMGEE_TEST_CHECK(tm7zzt.ActiveCount(105.0) == 3);
                                    IMGEE_TEST_CHECK(tm7zzt.ActiveCount(105.5) == 3); // Off-frame query respects stack hover-pause
                                    IMGEE_TEST_CHECK(hitRects7zzt.size() == 3);
                                    IMGEE_TEST_CHECK(maxAlphaCard2Paused == 255);

                                    // Disable pause_all_on_hover while still hovering Toast 0:
                                    // Toast 1 & Toast 2 must now expire cleanly while Toast 0 remains paused!
                                    tcfg7zzt.pause_all_on_hover = false;
                                    renderToastFrame7zzt(105.2, card0Hover7zzt, nullptr);
                                    renderToastFrame7zzt(105.6, card0Hover7zzt, nullptr);
                                    IMGEE_TEST_CHECK(tm7zzt.ActiveCount(105.6) == 1);

                                    // Re-enable pause_all_on_hover and post a toast with pause_on_hover = false:
                                    // hovering Toast 0 must NOT block expiration of an opt-out toast.
                                    tcfg7zzt.pause_all_on_hover = true;
                                    ImGui::ToastRequest unpausable7zzt;
                                    unpausable7zzt.title          = "Ephemeral";
                                    unpausable7zzt.body           = "Opt-out of hover pause.";
                                    unpausable7zzt.duration_sec   = 1.0f;
                                    unpausable7zzt.pause_on_hover = false;
                                    tm7zzt.Post(unpausable7zzt, 105.6);
                                    IMGEE_TEST_CHECK(tm7zzt.ActiveCount(105.6) == 2);
                                    renderToastFrame7zzt(106.0, card0Hover7zzt, nullptr);
                                    renderToastFrame7zzt(107.0, card0Hover7zzt, nullptr);
                                    IMGEE_TEST_CHECK(tm7zzt.ActiveCount(107.0) == 1);
                                }

                                ImGui::GetStyle() = savedStyle7zzt;
                            }
                        }
                    }
                }
            }
        }
    }

    // Verify ImGee::Shutdown() purges all 4 cached GPU textures via HostBackend::DeleteTexture
    IMGEE_TEST_CHECK(gpuState.createdCount == 4);
    IMGEE_TEST_CHECK(gpuState.deletedCount == 0);
    ImGee::Shutdown();
    IMGEE_TEST_CHECK(gpuState.deletedCount == 4);

    ImGui::DestroyContext(ctx);
    std::remove(tempPngName.c_str());

    std::printf("[PASS] ImGee standalone smoke & stack-integrity suite succeeded (ImGui %s).\n", IMGUI_VERSION);
    return 0;
}
