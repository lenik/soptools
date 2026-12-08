/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef MODEL_SUITE_SCHEMA_HPP
#define MODEL_SUITE_SCHEMA_HPP

#include <map>
#include <string>
#include <utility>
#include <vector>

/* Per-step enablement rules (from Require-* attributes in step files). */
struct SopStepRequire {
    /* Require-<enum>: value [, value …] — enum must be one of these. */
    std::map<std::string, std::vector<std::string>> enums;
    std::vector<std::string> all_bits;  /* Require-All */
    std::vector<std::string> any_bits;  /* Require-Any */
    std::vector<std::string> none_bits; /* Require-None */

    bool empty() const {
        return enums.empty() && all_bits.empty() && any_bits.empty() && none_bits.empty();
    }
};

struct SopSuiteSchema {
    std::map<std::string, std::vector<std::string>> enums; /* name → allowed values */
    std::vector<std::string> bits;
    std::map<std::string, std::string> enum_defaults; /* name → value */
    std::map<std::string, bool> bit_defaults;         /* name → on/off */
    std::map<std::string, std::string> labels;        /* id → display (default locale) */
    std::map<std::string, std::map<std::string, std::string>> locale_labels; /* zh_CN → … */

    bool empty() const { return enums.empty() && bits.empty(); }
};

struct SopConfigState {
    std::map<std::string, std::string> enums;
    std::map<std::string, bool> bits;
};

/* Load suite/<name>/schema.json (path = file). Returns empty schema on failure. */
SopSuiteSchema load_suite_schema(const std::string &schema_path, std::string *error = nullptr);
/* Resolve schema.json beside the language branch: …/suite/<name>/schema.json */
std::string suite_schema_path_for_sop_dir(const std::string &sop_dir);

SopConfigState suite_config_defaults(const SopSuiteSchema &schema);
bool step_satisfies_config(const SopStepRequire &req, const SopConfigState &cfg);
std::string suite_label(const SopSuiteSchema &schema, const std::string &id, const std::string &locale);

/* Validate -D/--define NAME[=VALUE] against schema. On failure sets *error. */
bool validate_suite_config_defines(
    const SopSuiteSchema &schema,
    const std::vector<std::pair<std::string, std::string>> &defines, std::string *error = nullptr);

#endif /* MODEL_SUITE_SCHEMA_HPP */
