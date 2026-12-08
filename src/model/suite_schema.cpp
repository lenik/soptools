/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "model/suite_schema.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

std::string suite_schema_path_for_sop_dir(const std::string &sop_dir) {
    const fs::path branch = fs::path(sop_dir).lexically_normal();
    const fs::path suite = branch.parent_path();
    return (suite / "schema.json").string();
}

SopSuiteSchema load_suite_schema(const std::string &schema_path, std::string *error) {
    SopSuiteSchema out;
    std::ifstream in(schema_path);
    if (!in) {
        if (error) {
            *error = "cannot read " + schema_path;
        }
        return out;
    }
    nlohmann::json j;
    try {
        in >> j;
    } catch (const std::exception &ex) {
        if (error) {
            *error = std::string("schema json: ") + ex.what();
        }
        return out;
    }

    if (j.contains("enums") && j["enums"].is_object()) {
        for (auto it = j["enums"].begin(); it != j["enums"].end(); ++it) {
            if (!it.value().is_array()) {
                continue;
            }
            std::vector<std::string> vals;
            for (const auto &v : it.value()) {
                if (v.is_string()) {
                    vals.push_back(v.get<std::string>());
                }
            }
            if (!vals.empty()) {
                out.enums[it.key()] = vals;
            }
        }
    }
    if (j.contains("bits") && j["bits"].is_array()) {
        for (const auto &v : j["bits"]) {
            if (v.is_string()) {
                out.bits.push_back(v.get<std::string>());
            }
        }
    }
    if (j.contains("%default") && j["%default"].is_object()) {
        for (auto it = j["%default"].begin(); it != j["%default"].end(); ++it) {
            if (it.value().is_boolean()) {
                out.bit_defaults[it.key()] = it.value().get<bool>();
            } else if (it.value().is_string()) {
                out.enum_defaults[it.key()] = it.value().get<std::string>();
            }
        }
    }
    auto load_labels = [&](const char *key, std::map<std::string, std::string> *dest) {
        if (!j.contains(key) || !j[key].is_object()) {
            return;
        }
        for (auto it = j[key].begin(); it != j[key].end(); ++it) {
            if (it.value().is_string()) {
                (*dest)[it.key()] = it.value().get<std::string>();
            }
        }
    };
    load_labels("%label", &out.labels);
    if (j.contains("%label.zh_CN") && j["%label.zh_CN"].is_object()) {
        load_labels("%label.zh_CN", &out.locale_labels["zh_CN"]);
    }
    return out;
}

SopConfigState suite_config_defaults(const SopSuiteSchema &schema) {
    SopConfigState cfg;
    for (const auto &kv : schema.enums) {
        const auto dit = schema.enum_defaults.find(kv.first);
        if (dit != schema.enum_defaults.end()) {
            cfg.enums[kv.first] = dit->second;
        } else if (!kv.second.empty()) {
            cfg.enums[kv.first] = kv.second.front();
        }
    }
    for (const std::string &bit : schema.bits) {
        const auto dit = schema.bit_defaults.find(bit);
        cfg.bits[bit] = dit != schema.bit_defaults.end() ? dit->second : false;
    }
    return cfg;
}

bool step_satisfies_config(const SopStepRequire &req, const SopConfigState &cfg) {
    if (req.empty()) {
        return true;
    }
    for (const auto &kv : req.enums) {
        const auto it = cfg.enums.find(kv.first);
        if (it == cfg.enums.end()) {
            return false;
        }
        bool ok = false;
        for (const std::string &v : kv.second) {
            if (v == it->second) {
                ok = true;
                break;
            }
        }
        if (!ok) {
            return false;
        }
    }
    for (const std::string &bit : req.all_bits) {
        const auto it = cfg.bits.find(bit);
        if (it == cfg.bits.end() || !it->second) {
            return false;
        }
    }
    if (!req.any_bits.empty()) {
        bool any = false;
        for (const std::string &bit : req.any_bits) {
            const auto it = cfg.bits.find(bit);
            if (it != cfg.bits.end() && it->second) {
                any = true;
                break;
            }
        }
        if (!any) {
            return false;
        }
    }
    for (const std::string &bit : req.none_bits) {
        const auto it = cfg.bits.find(bit);
        if (it != cfg.bits.end() && it->second) {
            return false;
        }
    }
    return true;
}

bool validate_suite_config_defines(
    const SopSuiteSchema &schema,
    const std::vector<std::pair<std::string, std::string>> &defines, std::string *error) {
    auto set_err = [&](const std::string &msg) {
        if (error) {
            *error = msg;
        }
        return false;
    };
    auto parse_bool = [](const std::string &raw, bool *out) -> bool {
        std::string v = raw;
        for (char &c : v) {
            if (c >= 'A' && c <= 'Z') {
                c = static_cast<char>(c - 'A' + 'a');
            }
        }
        if (v.empty() || v == "1" || v == "true" || v == "yes" || v == "on") {
            *out = true;
            return true;
        }
        if (v == "0" || v == "false" || v == "no" || v == "off") {
            *out = false;
            return true;
        }
        return false;
    };

    for (const auto &kv : defines) {
        const std::string &name = kv.first;
        const std::string &value = kv.second;
        if (schema.enums.count(name)) {
            if (value.empty()) {
                return set_err("-D/--define " + name + ": enum requires NAME=VALUE");
            }
            const auto &allowed = schema.enums.at(name);
            if (std::find(allowed.begin(), allowed.end(), value) == allowed.end()) {
                return set_err("-D/--define " + name + "=" + value + ": value not in schema.json");
            }
            continue;
        }
        bool is_bit = false;
        for (const std::string &b : schema.bits) {
            if (b == name) {
                is_bit = true;
                break;
            }
        }
        if (is_bit) {
            bool on = false;
            if (!parse_bool(value, &on)) {
                return set_err("-D/--define " + name + "=" + value + ": expected true/false");
            }
            continue;
        }
        return set_err("-D/--define " + name + ": unknown (not in suite schema.json)");
    }
    return true;
}

std::string suite_label(const SopSuiteSchema &schema, const std::string &id, const std::string &locale) {
    if (!locale.empty()) {
        const auto lit = schema.locale_labels.find(locale);
        if (lit != schema.locale_labels.end()) {
            const auto it = lit->second.find(id);
            if (it != lit->second.end()) {
                return it->second;
            }
        }
    }
    const auto it = schema.labels.find(id);
    if (it != schema.labels.end()) {
        return it->second;
    }
    return id;
}
