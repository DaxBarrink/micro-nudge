#pragma once

#include <slc/slc.hpp>

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace micro_nudge {

struct BotAction {
    uint64_t frame = 0;
    uint8_t type = 0; // 1 = jump, 2 = left, 3 = right
    bool holding = false;
    bool player2 = false;
};

struct BotReplay {
    double tps = 240.0;
    std::vector<BotAction> actions;
};

inline bool loadSlc(const std::string& path, BotReplay& out, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open file";
        return false;
    }

    auto result = slc::Replay<>::read(in);
    if (!result) {
        error = "invalid or unsupported slc file (slc v3 expected)";
        return false;
    }

    out.tps = result->m_meta.m_tps;
    out.actions.clear();
    for (auto& atom : result->m_atoms.m_atoms) {
        if (auto* a = std::get_if<slc::v3::ActionAtom>(&atom)) {
            for (auto& act : a->m_actions) {
                if (static_cast<int>(act.m_type) <= 3) {
                    out.actions.push_back(BotAction{
                        act.m_frame,
                        static_cast<uint8_t>(act.m_type),
                        act.m_holding,
                        act.m_player2,
                    });
                }
            }
        }
    }
    return true;
}

} // namespace micro_nudge
