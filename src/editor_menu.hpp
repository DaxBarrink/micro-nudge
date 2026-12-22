#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/cocos/label_nodes/CCLabelBMFont.h>
#include <Geode/utils/file.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>

#include "slc_loader.hpp"
#include "tuner.hpp"

#include <cstdio>
#include <string>
#include <utility>

using namespace geode::prelude;

constexpr int SPIKE_OBJECT_ID = 8;

namespace micro_nudge {
    inline Spike g_placeSpikes[2];
    inline bool g_placeValid = false;
}

// Editor settings popup:
//   - import a .slc macro through a file picker
//   - set TPS
//   - shows macro duration in seconds = last input frame / TPS
//   - start / stop values in seconds, with the selected segment length
//   - place the 2 spikes into the current editor level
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

    void placeObjects() {
        auto editor = LevelEditorLayer::get();
        if (!editor || !editor->m_objectLayer) {
            FLAlertLayer::create("micro-nudge", "could not load editor", "OK")->show();
            return;
        }

        auto director = CCDirector::sharedDirector();
        auto size = director->getVisibleSize();
        auto origin = director->getVisibleOrigin();

        int pasted = 0;
        for (int i = 0; i < 2; i++) {
            micro_nudge::Vec2 pos;
            if (micro_nudge::g_placeValid) {
                pos = micro_nudge::g_placeSpikes[i].pos;
            } else {
                pos = {origin.x + size.width / 2.f + (i == 0 ? -30.f : 30.f),
                       origin.y + size.height / 2.f};
            }
            auto obj = GameObject::createWithKey(SPIKE_OBJECT_ID);
            if (!obj) continue;
            obj->m_objectID = SPIKE_OBJECT_ID;
            obj->setScale(0.1f);
            obj->setPosition({pos.x, pos.y});
            obj->setVisible(true);
            editor->m_objectLayer->addChild(obj);
            pasted++;
        }

        if (pasted > 0) {
            FLAlertLayer::create("micro-nudge",
                std::to_string(pasted) + " objects pasted", "OK")->show();
        } else {
            FLAlertLayer::create("micro-nudge", "could not load objects", "OK")->show();
        }
    }

    bool init() {
        if (!Popup::init(400.f, 320.f)) return false;
        setTitle("micro-nudge settings");

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        auto importBtn = CCMenuItemExt::createSpriteExtra(
            ButtonSprite::create("Import macro"), [this](auto) { importMacro(); });
        importBtn->setPosition({200.f, 268.f});
        menu->addChild(importBtn);
        auto calcBtn = CCMenuItemExt::createSpriteExtra(
            ButtonSprite::create("Calculate"), [this](auto) { updateLabels(); });
        calcBtn->setPosition({200.f, 60.f});
        menu->addChild(calcBtn);
        auto placeBtn = CCMenuItemExt::createSpriteExtra(
            ButtonSprite::create("Place"), [this](auto) { placeObjects(); });
        placeBtn->setPosition({200.f, 30.f});
        menu->addChild(placeBtn);
        addChild(menu);

        auto addLabel = [this](const char* text, float x, float y) {
            auto label = CCLabelBMFont::create(text, "bigFont.fnt");
            label->setScale(0.6f);
            label->setPosition({x, y});
            addChild(label);
        };
        addLabel("TPS", 70.f, 225.f);
        addLabel("Start (s)", 85.f, 185.f);
        addLabel("Stop (s)", 80.f, 145.f);

        m_tpsInput = geode::TextInput::create(110.f, "TPS");
        m_tpsInput->setCommonFilter(geode::CommonFilter::UFloat);
        m_tpsInput->setPosition({260.f, 225.f});
        addChild(m_tpsInput);

        m_startInput = geode::TextInput::create(110.f, "Start");
        m_startInput->setCommonFilter(geode::CommonFilter::UFloat);
        m_startInput->setPosition({270.f, 185.f});
        addChild(m_startInput);

        m_stopInput = geode::TextInput::create(110.f, "Stop");
        m_stopInput->setCommonFilter(geode::CommonFilter::UFloat);
        m_stopInput->setPosition({270.f, 145.f});
        addChild(m_stopInput);

        m_durationLabel = CCLabelBMFont::create("Duration: import a macro", "bigFont.fnt");
        m_durationLabel->setScale(0.6f);
        m_durationLabel->setPosition({200.f, 110.f});
        addChild(m_durationLabel);

        m_segmentLabel = CCLabelBMFont::create("Segment: set start & stop", "bigFont.fnt");
        m_segmentLabel->setScale(0.6f);
        m_segmentLabel->setPosition({200.f, 90.f});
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
