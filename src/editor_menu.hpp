#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/cocos/label_nodes/CCLabelBMFont.h>
#include <Geode/utils/file.hpp>
#include <Geode/utils/async.hpp>

#include "slc_loader.hpp"

#include <cstdio>
#include <string>
#include <utility>

using namespace geode::prelude;

// Editor settings popup:
//   - import a .slc macro (bot.slc from the mod save dir)
//   - set TPS
//   - shows macro duration in seconds = last input frame / TPS
//   - start / stop values in seconds, with the selected segment length
class SettingsPopup : public geode::Popup {
protected:
    geode::TextInput* m_tpsInput = nullptr;
    geode::TextInput* m_startInput = nullptr;
    geode::TextInput* m_stopInput = nullptr;
    cocos2d::CCLabelBMFont* m_durationLabel = nullptr;
    cocos2d::CCLabelBMFont* m_segmentLabel = nullptr;
    micro_nudge::BotReplay m_replay;
    bool m_hasReplay = false;
    uint64_t m_lastFrame = 0;

    static std::string fmt2(double v) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.2f", v);
        return std::string(buf);
    }

    static bool parseDouble(std::string const& s, double& out) {
        try {
            size_t pos = 0;
            out = std::stod(s, &pos);
            return pos == s.size();
        } catch (...) {
            return false;
        }
    }

    void updateLabels() {
        double tps = 0.0;
        if (!parseDouble(m_tpsInput->getString(), tps) || tps <= 0.0) {
            tps = m_hasReplay ? m_replay.tps : 240.0;
        }
        if (m_hasReplay && tps > 0.0) {
            double duration = static_cast<double>(m_lastFrame) / tps;
            std::string text = "Duration: " + fmt2(duration) + " s";
            m_durationLabel->setString(text.c_str());
        } else {
            m_durationLabel->setString("Duration: import a macro");
        }

        double start = 0.0, stop = 0.0;
        bool hasStart = parseDouble(m_startInput->getString(), start);
        bool hasStop = parseDouble(m_stopInput->getString(), stop);
        if (hasStart && hasStop) {
            std::string text = "Segment: " + fmt2(stop - start) + " s";
            m_segmentLabel->setString(text.c_str());
        } else {
            m_segmentLabel->setString("Segment: set start & stop");
        }
    }

    void loadMacro(std::string const& path) {
        micro_nudge::BotReplay rep;
        std::string error;
        if (!micro_nudge::loadSlc(path, rep, error) || rep.actions.empty()) {
            FLAlertLayer::create("micro-nudge",
                "Could not import macro at:\n" + path + "\n(" + error + ")", "OK")
                ->show();
            return;
        }
        m_replay = std::move(rep);
        m_hasReplay = true;
        m_lastFrame = m_replay.actions.back().frame;
        m_tpsInput->setString(fmt2(m_replay.tps));
        updateLabels();
    }

    void importMacro() {
        async::spawn(file::pick(file::PickMode::OpenFile, file::FilePickOptions {
            .filters = { file::FilePickOptions::Filter {
                .description = "SLC Replays",
                .files = { "*.slc" },
            }}
        }), [this](Result<std::optional<asp::fs::Path>> result) {
            if (result.isOk() && result.unwrap().has_value()) {
                auto path = std::move(result).unwrap().value();
                loadMacro(path.string());
            } else if (!result.isOk()) {
                FLAlertLayer::create("Unable to Select File", result.unwrapErr(), "OK")
                    ->show();
            }
        });
    }

    bool init() {
        if (!Popup::init(360.f, 300.f)) return false;
        setTitle("micro-nudge settings");

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        auto importBtn = CCMenuItemExt::createSpriteExtra(
            ButtonSprite::create("Import macro"), [this](auto) { importMacro(); });
        importBtn->setPosition({180.f, 250.f});
        menu->addChild(importBtn);
        auto calcBtn = CCMenuItemExt::createSpriteExtra(
            ButtonSprite::create("Calculate"), [this](auto) { updateLabels(); });
        calcBtn->setPosition({180.f, 40.f});
        menu->addChild(calcBtn);
        addChild(menu);

        auto tpsLabel = CCLabelBMFont::create("TPS", "bigFont.fnt");
        tpsLabel->setPosition({60.f, 205.f});
        addChild(tpsLabel);
        m_tpsInput = geode::TextInput::create(110.f, "TPS");
        m_tpsInput->setCommonFilter(geode::CommonFilter::UFloat);
        m_tpsInput->setPosition({210.f, 205.f});
        addChild(m_tpsInput);

        auto startLabel = CCLabelBMFont::create("Start (s)", "bigFont.fnt");
        startLabel->setPosition({70.f, 165.f});
        addChild(startLabel);
        m_startInput = geode::TextInput::create(110.f, "Start");
        m_startInput->setCommonFilter(geode::CommonFilter::UFloat);
        m_startInput->setPosition({220.f, 165.f});
        addChild(m_startInput);

        auto stopLabel = CCLabelBMFont::create("Stop (s)", "bigFont.fnt");
        stopLabel->setPosition({65.f, 125.f});
        addChild(stopLabel);
        m_stopInput = geode::TextInput::create(110.f, "Stop");
        m_stopInput->setCommonFilter(geode::CommonFilter::UFloat);
        m_stopInput->setPosition({220.f, 125.f});
        addChild(m_stopInput);

        m_durationLabel = CCLabelBMFont::create("Duration: import a macro", "bigFont.fnt");
        m_durationLabel->setPosition({180.f, 85.f});
        addChild(m_durationLabel);
        m_segmentLabel = CCLabelBMFont::create("Segment: set start & stop", "bigFont.fnt");
        m_segmentLabel->setPosition({180.f, 65.f});
        addChild(m_segmentLabel);

        updateLabels();
        return true;
    }

public:
    static SettingsPopup* create() {
        auto p = new SettingsPopup();
        if (p && p->init()) {
            p->autorelease();
            log::info("micro-nudge: settings popup created");
            return p;
        }
        log::info("micro-nudge: settings popup init failed");
        delete p;
        return nullptr;
    }
};
