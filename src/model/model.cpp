/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#define _POSIX_C_SOURCE 200809L

#include "model/model.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <regex>
#include <sstream>
#include <sys/stat.h>

std::string sop_step_id(const SopStep &step) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%03d%c%s", step.seq, step.variant, step.role_slug.c_str());
    return buf;
}

std::string sop_short_id(int seq, char variant) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%03d%c", seq, variant);
    return buf;
}

std::string sop_short_id(const SopStep &step) {
    return sop_short_id(step.seq, step.variant);
}

std::string find_step_id_by_short(const SopDefinition &def, const std::string &short_id) {
    for (const auto &kv : def.steps) {
        if (sop_short_id(kv.second) == short_id) {
            return kv.first;
        }
    }
    return {};
}

std::string resolve_origin_ref(const SopDefinition &def, const std::string &ref) {
    std::string r = ref;
    while (!r.empty() && std::isspace(static_cast<unsigned char>(r.front()))) {
        r.erase(r.begin());
    }
    while (!r.empty() && std::isspace(static_cast<unsigned char>(r.back()))) {
        r.pop_back();
    }
    if (r.empty()) {
        return {};
    }
    if (def.steps.count(r)) {
        return r;
    }
    {
        const std::string aliased = resolve_step_id_alias(def, r);
        if (!aliased.empty() && def.steps.count(aliased)) {
            return aliased;
        }
    }
    {
        const std::string by_short = find_step_id_by_short(def, r);
        if (!by_short.empty()) {
            return by_short;
        }
    }
    /* Digits only, or digits + trailing letter: 20 / 020 / 020a */
    size_t i = 0;
    while (i < r.size() && std::isdigit(static_cast<unsigned char>(r[i]))) {
        i++;
    }
    if (i == 0) {
        return {};
    }
    int seq = 0;
    try {
        seq = std::stoi(r.substr(0, i));
    } catch (...) {
        return {};
    }
    if (seq < 0 || seq > 999) {
        return {};
    }
    char variant = 'a';
    bool have_variant = false;
    if (i < r.size()) {
        const char c = r[i];
        if (i + 1 == r.size() && std::isalpha(static_cast<unsigned char>(c))) {
            variant = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            have_variant = true;
        } else {
            return {};
        }
    }
    if (have_variant) {
        return find_step_id_by_short(def, sop_short_id(seq, variant));
    }
    /* Seq only: prefer variant a, else lowest letter among steps with that seq. */
    std::string best;
    char best_var = 127;
    for (const auto &kv : def.steps) {
        if (kv.second.seq != seq) {
            continue;
        }
        if (kv.second.variant == 'a') {
            return kv.first;
        }
        if (kv.second.variant < best_var) {
            best_var = kv.second.variant;
            best = kv.first;
        }
    }
    return best;
}

std::string humanize_name(const std::string &name) {
    std::string out;
    out.reserve(name.size() + 8);
    for (size_t i = 0; i < name.size(); i++) {
        if (i == 0) {
            out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(name[i]))));
        } else if (name[i] == '_') {
            out.append(" ");
            if (i + 1 < name.size()) {
                out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(name[i + 1]))));
                i++;
            }
        } else {
            out.push_back(name[i]);
        }
    }
    return out;
}

std::string pad_role_slug(const std::string &slug) {
    /* Align role field to width 6 (matches _shell). */
    const size_t width = 6;
    if (slug.size() >= width) {
        return slug;
    }
    return std::string(width - slug.size(), '_') + slug;
}

std::string resolve_step_id_alias(const SopDefinition &def, const std::string &id) {
    if (def.steps.count(id)) {
        return id;
    }
    auto try_one = [&](const std::string &from, const std::string &to) -> std::string {
        if (id.size() > from.size() && id.compare(id.size() - from.size(), from.size(), from) == 0) {
            const std::string cand = id.substr(0, id.size() - from.size()) + to;
            if (def.steps.count(cand)) {
                return cand;
            }
        }
        return {};
    };
    if (auto a = try_one("gpt", "chat"); !a.empty()) {
        return a;
    }
    if (auto a = try_one("codex", "code"); !a.empty()) {
        return a;
    }
    if (auto a = try_one("chat", "gpt"); !a.empty()) {
        return a;
    }
    if (auto a = try_one("code", "codex"); !a.empty()) {
        return a;
    }
    if (auto a = try_one("figma", "figm"); !a.empty()) {
        return a;
    }
    if (auto a = try_one("figm", "figma"); !a.empty()) {
        return a;
    }
    return id;
}

std::string SopStep::default_title() const {
    return humanize_name(name);
}

std::string SopStep::display_title() const {
    return title.empty() ? default_title() : title;
}

std::string SopStep::role_label() const {
    switch (role) {
    case SopRole::Shell:
        return "Shell";
    case SopRole::Chat:
        return "Chat";
    case SopRole::Code:
        return "Code";
    case SopRole::Figm:
        return "Figm";
    case SopRole::AltCode:
        return "Alt Code";
    default:
        return role_slug;
    }
}

bool SopStep::is_alt_branch() const {
    if (variant == 'z' || variant == 'Z') {
        return true;
    }
    return role == SopRole::AltCode || role_slug.rfind("alt_", 0) == 0;
}

bool SopStep::is_user() const {
    return role == SopRole::Chat || role == SopRole::Code || role == SopRole::Figm ||
           role == SopRole::AltCode || kind == SopStepKind::AiOutput;
}

bool SopStep::is_action() const {
    return !is_user();
}

bool SopStep::is_automatable() const {
    return is_action() && kind == SopStepKind::Shell && !shell_script.empty();
}

bool SopStep::is_prompt_copy() const {
    return role == SopRole::Chat || role == SopRole::Code || role == SopRole::Figm ||
           role == SopRole::AltCode;
}

bool SopStep::is_chat_get() const {
    return role == SopRole::Chat &&
           (extension == "get" ||
            (filename.size() >= 4 && filename.compare(filename.size() - 4, 4, ".get") == 0));
}

bool SopStep::is_figm_get() const {
    return role == SopRole::Figm &&
           (extension == "get" ||
            (filename.size() >= 4 && filename.compare(filename.size() - 4, 4, ".get") == 0));
}

bool SopStep::is_paste_get() const {
    return is_chat_get() || is_figm_get();
}

bool SopStep::is_code() const {
    return role == SopRole::Code || role == SopRole::AltCode;
}

bool SopStep::has_parse_format(const std::string &fmt) const {
    std::string want = fmt;
    for (char &ch : want) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    for (const auto &f : parse_formats) {
        if (f == want) {
            return true;
        }
    }
    return false;
}

std::vector<std::string> build_active_step_order(
    const SopDefinition &def,
    const std::map<int, std::string> &active_branches,
    const std::map<std::string, bool> &excluded) {
    auto is_excluded = [&](const std::string &id) {
        const auto it = excluded.find(id);
        return it != excluded.end() && it->second;
    };
    std::vector<std::string> order;
    for (int seq : def.seq_order) {
        const auto git = def.branch_groups.find(seq);
        if (git == def.branch_groups.end() || git->second.step_ids.empty()) {
            continue;
        }
        const SopBranchGroup &group = git->second;
        if (group.step_ids.size() == 1) {
            if (!is_excluded(group.step_ids.front())) {
                order.push_back(group.step_ids.front());
            }
            continue;
        }
        if (group.kind == SopBranchKind::Parallel) {
            for (const std::string &id : group.step_ids) {
                if (!is_excluded(id)) {
                    order.push_back(id);
                }
            }
            continue;
        }
        std::string chosen;
        const auto bit = active_branches.find(seq);
        if (bit != active_branches.end() && !is_excluded(bit->second)) {
            chosen = bit->second;
        } else {
            for (const std::string &id : group.step_ids) {
                if (!is_excluded(id)) {
                    chosen = id;
                    break;
                }
            }
        }
        if (!chosen.empty()) {
            order.push_back(chosen);
        }
    }
    return order;
}
