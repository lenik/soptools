/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#define _POSIX_C_SOURCE 200809L

#include "model/model.hpp"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdio>
#include <dirent.h>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <sys/stat.h>

namespace fs = std::filesystem;

namespace {

std::string trim(const std::string &s) {
    size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) {
        b++;
    }
    size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) {
        e--;
    }
    return s.substr(b, e - b);
}

std::string strip_quotes(const std::string &s) {
    if (s.size() >= 2 &&
        ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
        return s.substr(1, s.size() - 2);
    }
    return s;
}

bool looks_like_path(const std::string &line) {
    if (line.empty() || line.find('\n') != std::string::npos) {
        return false;
    }
    if (line.find(' ') != std::string::npos) {
        return false;
    }
    if (line.find('#') != std::string::npos) {
        return false;
    }
    static const std::regex ext(
        R"(^[\w./-]+\.(md|ts|tsx|js|jsx|json|sql|prisma|yaml|yml|txt|sh)$)",
        std::regex::icase);
    if (std::regex_match(line, ext)) {
        return true;
    }
    if (line.find('/') == std::string::npos) {
        return false;
    }
    static const std::regex re(R"(^[\w./-]+$)");
    return std::regex_match(line, re);
}

std::string ascii_lower(std::string s) {
    for (char &c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::vector<std::string> split_csv_items(const std::string &value) {
    std::vector<std::string> out;
    std::stringstream ss(value);
    std::string item;
    while (std::getline(ss, item, ',')) {
        item = trim(item);
        if (!item.empty()) {
            out.push_back(item);
        }
    }
    return out;
}

/* Require-color: blue, green | Require-All/Any/None: bit [, bit …] */
bool parse_require_attribute(const std::string &raw_key, const std::string &value, SopStep &step) {
    const std::string key = ascii_lower(raw_key);
    if (key.rfind("require-", 0) != 0 || key.size() <= 8) {
        return false;
    }
    const std::string rest = key.substr(8);
    auto items = split_csv_items(value);
    if (items.empty()) {
        return true;
    }
    if (rest == "all") {
        step.require.all_bits.insert(step.require.all_bits.end(), items.begin(), items.end());
    } else if (rest == "any") {
        step.require.any_bits.insert(step.require.any_bits.end(), items.begin(), items.end());
    } else if (rest == "none") {
        step.require.none_bits.insert(step.require.none_bits.end(), items.begin(), items.end());
    } else {
        auto &vals = step.require.enums[rest];
        vals.insert(vals.end(), items.begin(), items.end());
    }
    return true;
}

void parse_frontmatter_line(const std::string &line, SopStep &step) {
    const size_t colon = line.find(':');
    if (colon == std::string::npos) {
        return;
    }
    const std::string key = trim(line.substr(0, colon));
    const std::string value = strip_quotes(trim(line.substr(colon + 1)));
    if (parse_require_attribute(key, value, step)) {
        return;
    }
    if (key == "title") {
        step.title = value;
    } else if (key == "description") {
        step.description = value;
    } else if (key == "type") {
        if (value == "shell") {
            step.kind = SopStepKind::Shell;
        } else if (value == "ai") {
            step.kind = SopStepKind::AiOutput;
        } else if (value == "manual") {
            step.kind = SopStepKind::Manual;
        }
    } else if (key == "output" || key == "outputs") {
        std::stringstream ss(value);
        std::string item;
        while (std::getline(ss, item, ',')) {
            item = trim(item);
            if (!item.empty()) {
                step.output_paths.push_back(item);
            }
        }
    } else if (key == "complete" || key == "complete.files") {
        std::stringstream ss(value);
        std::string item;
        while (std::getline(ss, item, ',')) {
            item = trim(item);
            if (!item.empty()) {
                step.completion.files_exist.push_back(item);
            }
        }
    } else if (key == "complete.shell") {
        step.completion.wait_shell = value == "true" || value == "1" || value == "yes";
    } else if (key == "branch") {
        if (value == "parallel") {
            step.branch_kind = SopBranchKind::Parallel;
        } else if (value == "select") {
            step.branch_kind = SopBranchKind::Select;
        }
    } else if (key == "extend") {
        const std::string v = ascii_lower(value);
        if (v == "previous" || v == "prev") {
            step.extend = SopExtend::Previous;
        } else if (v == "next") {
            step.extend = SopExtend::Next;
        }
    } else if (key == "parent" || key == "parents") {
        std::stringstream ss(value);
        std::string item;
        while (std::getline(ss, item, ',')) {
            item = trim(item);
            if (!item.empty()) {
                step.parents.push_back(item);
            }
        }
    }
}

void extract_markdown_metadata(SopStep &step) {
    const std::regex heading_re(R"(^#\s+(.+)$)", std::regex::multiline);
    std::smatch m;
    if (step.title.empty() && std::regex_search(step.body, m, heading_re)) {
        step.title = trim(m[1].str());
    }

    if (step.description.empty()) {
        std::istringstream in(step.body);
        std::string line;
        bool past_title = false;
        while (std::getline(in, line)) {
            line = trim(line);
            if (line.empty()) {
                continue;
            }
            if (!past_title) {
                if (line.rfind("#", 0) == 0) {
                    past_title = true;
                }
                continue;
            }
            if (line.rfind("#", 0) == 0 || line.rfind("```", 0) == 0) {
                break;
            }
            step.description = line;
            break;
        }
    }

    /* ```bash fences in chat/code prompts are examples, not runnable step
     * scripts — only shell-role markdown may promote a fence to shell_script
     * (otherwise 010a was mis-typed as Shell and precheck-excluded). */
    if (step.role == SopRole::Shell) {
        const std::regex bash_re(R"(```(?:bash|sh)\s*\n([\s\S]*?)```)", std::regex::icase);
        if (std::regex_search(step.body, m, bash_re)) {
            step.shell_script = trim(m[1].str());
        }
    }

    const std::regex text_block_re(R"(```text\s*\n([\s\S]*?)```)", std::regex::icase);
    auto begin = std::sregex_iterator(step.body.begin(), step.body.end(), text_block_re);
    auto end = std::sregex_iterator();
    for (auto it = begin; it != end; ++it) {
        std::istringstream block(trim((*it)[1].str()));
        std::string line;
        while (std::getline(block, line)) {
            line = trim(line);
            if (line.empty() || line == "# only if needed") {
                continue;
            }
            if (looks_like_path(line)) {
                step.output_paths.push_back(line);
                if (step.completion.files_exist.empty()) {
                    step.completion.files_exist.push_back(line);
                }
            }
        }
    }

    step.output_paths.erase(
        std::unique(step.output_paths.begin(), step.output_paths.end()),
        step.output_paths.end());
    step.completion.files_exist.erase(
        std::unique(step.completion.files_exist.begin(), step.completion.files_exist.end()),
        step.completion.files_exist.end());
}

std::string strip_role_padding(const std::string &raw) {
    size_t i = 0;
    while (i < raw.size() && raw[i] == '_') {
        i++;
    }
    return raw.substr(i);
}

SopFileLink parse_file_link(const std::string &value) {
    const std::string v = ascii_lower(trim(value));
    if (v.empty() || v == "default" || v == "auto") {
        return SopFileLink::Default;
    }
    if (v == "none" || v == "copy") {
        return SopFileLink::None;
    }
    if (v == "inode" || v == "hard" || v == "hardlink") {
        return SopFileLink::Inode;
    }
    if (v == "sym" || v == "symlink" || v == "symbolic") {
        return SopFileLink::Sym;
    }
    return SopFileLink::Default;
}

SopInteraction parse_interaction(const std::string &value) {
    const std::string v = ascii_lower(trim(value));
    if (v == "select" || v == "ui" || v == "dialog") {
        return SopInteraction::Select;
    }
    return SopInteraction::None;
}

bool is_editor_modeline(const std::string &line) {
    const std::string t = trim(line);
    if (t.empty()) {
        return false;
    }
    /* Emacs: -*- mode: markdown -*-  or  -*- Mode: Markdown; -*- */
    if (t.find("-*-") != std::string::npos) {
        const std::string lower = ascii_lower(t);
        if (lower.find("mode:") != std::string::npos || lower.find("filetype:") != std::string::npos) {
            return true;
        }
        /* bare -*- markdown -*- also common */
        if (lower.find("markdown") != std::string::npos) {
            return true;
        }
    }
    /* Vim: vim: set ft=markdown :  /  vi: set filetype=markdown : */
    static const std::regex vim_re(
        R"(^(?:#\s*)?(?:vi|vim|ex):\s*.*\b(?:ft|filetype|syntax)\s*=\s*markdown\b.*)",
        std::regex::icase);
    if (std::regex_match(t, vim_re)) {
        return true;
    }
    /* Also ignore shorter "vim: set ft=markdown :" without requiring markdown in regex above —
     * already covered. Accept any vim modeline mentioning ft=/filetype=. */
    static const std::regex vim_any(
        R"(^(?:#\s*)?(?:vi|vim|ex):\s*set?\s+.*)",
        std::regex::icase);
    return std::regex_match(t, vim_any);
}

bool parse_append_to_value(const std::string &value, SopAppendTo &out) {
    /* dest from pattern [(delete|remove)] */
    static const std::regex re(
        R"(^(.+?)\s+from\s+(\S+?)(?:\s*\((delete|remove)\))?\s*$)",
        std::regex::icase);
    std::smatch m;
    if (!std::regex_match(value, m, re)) {
        return false;
    }
    out.dest = trim(m[1].str());
    out.pattern = trim(m[2].str());
    if (out.pattern.size() >= 2 &&
        ((out.pattern.front() == '"' && out.pattern.back() == '"') ||
         (out.pattern.front() == '\'' && out.pattern.back() == '\''))) {
        out.pattern = out.pattern.substr(1, out.pattern.size() - 2);
    }
    out.delete_src = m[3].matched;
    return !out.dest.empty() && !out.pattern.empty();
}

void parse_get_header_line(const std::string &line, SopStep &step) {
    if (is_editor_modeline(line)) {
        return;
    }
    const size_t colon = line.find(':');
    if (colon == std::string::npos) {
        return;
    }
    const std::string key = ascii_lower(trim(line.substr(0, colon)));
    const std::string value = trim(line.substr(colon + 1));
    if (parse_require_attribute(key, value, step)) {
        return;
    }
    if (key == "save-as" || key == "save_as" || key == "saveas") {
        step.save_as = value;
        if (!value.empty() &&
            std::find(step.output_paths.begin(), step.output_paths.end(), value) ==
                step.output_paths.end()) {
            step.output_paths.push_back(value);
        }
        if (!value.empty() &&
            std::find(step.completion.files_exist.begin(), step.completion.files_exist.end(),
                      value) == step.completion.files_exist.end()) {
            step.completion.files_exist.push_back(value);
        }
    } else if (key == "file-link" || key == "file_link" || key == "filelink") {
        step.file_link = parse_file_link(value);
    } else if (key == "parse") {
        std::stringstream ss(value);
        std::string item;
        while (std::getline(ss, item, ',')) {
            item = ascii_lower(trim(item));
            if (!item.empty()) {
                step.parse_formats.push_back(item);
            }
        }
    } else if (key == "interaction") {
        step.interaction = parse_interaction(value);
    } else if (key == "append-to" || key == "append_to" || key == "appendto") {
        SopAppendTo rule;
        if (parse_append_to_value(value, rule)) {
            step.append_tos.push_back(rule);
            if (!rule.dest.empty() &&
                std::find(step.output_paths.begin(), step.output_paths.end(), rule.dest) ==
                    step.output_paths.end()) {
                step.output_paths.push_back(rule.dest);
            }
        }
    } else if (key == "discard") {
        /* Editor modelines / ignored metadata, e.g. Discard: vim: set ft=markdown : */
        return;
    }
}

/* Leading RFC822-style headers on .get files until a blank line. */
std::string strip_get_headers(std::string content, SopStep &step) {
    std::istringstream in(content);
    std::string line;
    std::ostringstream rest;
    bool in_headers = true;
    bool saw_any = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (in_headers) {
            if (trim(line).empty()) {
                if (saw_any) {
                    in_headers = false;
                    continue;
                }
                /* Leading blank before headers — keep scanning. */
                continue;
            }
            if (is_editor_modeline(line)) {
                saw_any = true;
                continue;
            }
            if (line.find(':') != std::string::npos && line.rfind("#", 0) != 0) {
                parse_get_header_line(line, step);
                saw_any = true;
                continue;
            }
            /* Not a header line — treat remainder as body including this line. */
            in_headers = false;
            rest << line << '\n';
            continue;
        }
        /* Skip trailing/leading modelines that leaked into body. */
        if (is_editor_modeline(line) && rest.tellp() == 0) {
            continue;
        }
        rest << line << '\n';
    }
    if (!in.eof() && !content.empty() && content.back() != '\n') {
        /* keep trailing content from stream already handled */
    }
    std::string body = rest.str();
    if (body.empty() && !saw_any) {
        return content;
    }
    return body;
}


void extract_shell_script_metadata(SopStep &step) {
    std::istringstream in(step.body);
    std::string line;
    bool saw_shebang = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::string t = trim(line);
        if (t.empty()) {
            continue;
        }
        if (!saw_shebang && t.rfind("#!", 0) == 0) {
            saw_shebang = true;
            continue;
        }
        if (t.rfind("#", 0) == 0) {
            std::string rest = trim(t.substr(1));
            if (rest.rfind("parent:", 0) == 0 || rest.rfind("parents:", 0) == 0) {
                const size_t colon = rest.find(':');
                const std::string value = trim(rest.substr(colon + 1));
                std::stringstream ss(value);
                std::string item;
                while (std::getline(ss, item, ',')) {
                    item = trim(item);
                    if (!item.empty()) {
                        step.parents.push_back(item);
                    }
                }
                continue;
            }
            if (step.title.empty() && !rest.empty()) {
                step.title = rest;
                break;
            }
            continue;
        }
        break;
    }
    step.shell_script = step.body;
    step.kind = SopStepKind::Shell;
}

} /* namespace */

SopRole parse_role_slug(const std::string &slug) {
    if (slug == "sh" || slug == "shell") {
        return SopRole::Shell;
    }
    if (slug == "chat" || slug == "gpt") {
        return SopRole::Chat;
    }
    if (slug == "code" || slug == "codex") {
        return SopRole::Code;
    }
    if (slug == "figm" || slug == "figma") {
        return SopRole::Figm;
    }
    if (slug.rfind("alt_", 0) == 0) {
        return SopRole::AltCode;
    }
    return SopRole::Other;
}

SopStepKind infer_step_kind(const SopStep &step) {
    if (step.kind != SopStepKind::Manual) {
        return step.kind;
    }
    /* .sh / shell role only — do not treat ```bash examples in code prompts as
     * Shell (that made use-figma 010a run precheck and get excluded). */
    if (step.extension == "sh" || step.role == SopRole::Shell) {
        return SopStepKind::Shell;
    }
    if (step.role == SopRole::Chat || step.role == SopRole::Code || step.role == SopRole::Figm ||
        step.role == SopRole::AltCode) {
        return SopStepKind::AiOutput;
    }
    if (!step.shell_script.empty()) {
        return SopStepKind::Shell;
    }
    return SopStepKind::Manual;
}

std::optional<SopStep> parse_sop_file(const std::string &path) {
    std::ifstream in(path);
    if (!in) {
        return std::nullopt;
    }

    const size_t slash = path.find_last_of("/\\");
    const std::string filename = slash == std::string::npos ? path : path.substr(slash + 1);

    /* New: 020a.___gpt.create_prd.get / 004a._shell.ensure_layout.sh
     * Legacy: 020gpt.create_prd.md / 020alt_codex.create_prd.md */
    static const std::regex name_re_new(R"(^(\d{3})([a-zA-Z])\.(_*[^.]+)\.([^.]+)\.(md|sh|get)$)");
    static const std::regex name_re_legacy(R"(^(\d{3})([^.]+)\.([^.]+)\.md$)");
    std::smatch m;

    SopStep step;
    step.filename = filename;
    step.filepath = path;

    std::string ext;
    if (std::regex_match(filename, m, name_re_new)) {
        step.seq = std::stoi(m[1].str());
        step.variant = static_cast<char>(std::tolower(static_cast<unsigned char>(m[2].str()[0])));
        step.role_slug = strip_role_padding(m[3].str());
        step.name = m[4].str();
        ext = m[5].str();
    } else if (std::regex_match(filename, m, name_re_legacy)) {
        step.seq = std::stoi(m[1].str());
        step.role_slug = m[2].str();
        step.name = m[3].str();
        step.variant = step.role_slug.rfind("alt_", 0) == 0 ? 'z' : 'a';
        ext = "md";
    } else {
        return std::nullopt;
    }

    step.extension = ext;
    step.role = parse_role_slug(step.role_slug);
    /* Canonicalize legacy slugs so step ids / status keys stay stable. */
    if (step.role_slug == "gpt") {
        step.role_slug = "chat";
    } else if (step.role_slug == "codex") {
        step.role_slug = "code";
    } else if (step.role_slug == "figma") {
        step.role_slug = "figm";
    }

    std::ostringstream body;
    body << in.rdbuf();
    std::string content = body.str();

    if (ext == "sh") {
        step.body = content;
        extract_shell_script_metadata(step);
        step.completion.wait_shell = true;
        return step;
    }

    if (ext == "get") {
        content = strip_get_headers(std::move(content), step);
    }

    if (content.rfind("---", 0) == 0) {
        const size_t end = content.find("\n---", 3);
        if (end != std::string::npos) {
            std::istringstream fm(content.substr(3, end - 3));
            std::string line;
            while (std::getline(fm, line)) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                parse_frontmatter_line(line, step);
            }
            content = content.substr(end + 4);
            if (!content.empty() && content[0] == '\n') {
                content.erase(0, 1);
            }
        }
    }

    step.body = content;
    extract_markdown_metadata(step);
    step.kind = infer_step_kind(step);
    if (step.kind == SopStepKind::Shell) {
        step.completion.wait_shell = true;
    }
    return step;
}

bool write_sop_file(const SopStep &step, const std::string &dir, std::string *error) {
    char seq_buf[16];
    std::snprintf(seq_buf, sizeof(seq_buf), "%03d", step.seq);
    const std::string padded = pad_role_slug(step.role_slug);
    const std::string filename = std::string(seq_buf) + step.variant + "." + padded + "." + step.name +
                                 "." + step.extension;
    const std::string path = dir + "/" + filename;

    std::ostringstream content;
    if (step.extension == "sh") {
        content << (step.shell_script.empty() ? step.body : step.shell_script);
    } else if (step.extension == "get") {
        if (!step.save_as.empty()) {
            content << "Save-As: " << step.save_as << "\n";
        }
        if (step.file_link == SopFileLink::Inode) {
            content << "File-Link: inode\n";
        } else if (step.file_link == SopFileLink::Sym) {
            content << "File-Link: sym\n";
        } else if (step.file_link == SopFileLink::None) {
            content << "File-Link: none\n";
        }
        if (!step.parse_formats.empty()) {
            content << "Parse: ";
            for (size_t i = 0; i < step.parse_formats.size(); i++) {
                if (i) {
                    content << ", ";
                }
                content << step.parse_formats[i];
            }
            content << "\n";
        }
        if (step.interaction == SopInteraction::Select) {
            content << "Interaction: select\n";
        }
        for (const auto &rule : step.append_tos) {
            content << "Append-To: " << rule.dest << " from " << rule.pattern;
            if (rule.delete_src) {
                content << " (delete)";
            }
            content << "\n";
        }
        content << "\n";
        content << step.body;
        if (!step.body.empty() && step.body.back() != '\n') {
            content << "\n";
        }
    } else {
        const bool write_extend = step.extend != SopExtend::None;
        const bool write_parent = !step.parents.empty();
        if (write_extend || write_parent) {
            content << "---\n";
            if (step.extend == SopExtend::Previous) {
                content << "extend: previous\n";
            } else if (step.extend == SopExtend::Next) {
                content << "extend: next\n";
            }
            if (write_parent) {
                content << "parent: ";
                for (size_t i = 0; i < step.parents.size(); i++) {
                    if (i) {
                        content << ", ";
                    }
                    content << step.parents[i];
                }
                content << "\n";
            }
            content << "---\n\n";
        }
        content << step.body;
        if (!step.body.empty() && step.body.back() != '\n') {
            content << "\n";
        }
    }

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        if (error) {
            *error = "cannot write " + path;
        }
        return false;
    }
    out << content.str();
    return true;
}

bool same_step_type(const SopStep &a, const SopStep &b) {
    return a.role_slug == b.role_slug && a.extension == b.extension;
}

bool step_id_less(const SopDefinition &def, const std::string &a, const std::string &b) {
    const SopStep &sa = def.steps.at(a);
    const SopStep &sb = def.steps.at(b);
    if (sa.seq != sb.seq) {
        return sa.seq < sb.seq;
    }
    if (sa.variant != sb.variant) {
        return sa.variant < sb.variant;
    }
    if (sa.is_alt_branch() != sb.is_alt_branch()) {
        return !sa.is_alt_branch();
    }
    return sa.role_slug < sb.role_slug;
}

void rebuild_branch_groups(SopDefinition &def) {
    def.seq_order.clear();
    def.branch_groups.clear();
    for (const auto &kv : def.steps) {
        const SopStep &step = kv.second;
        if (std::find(def.seq_order.begin(), def.seq_order.end(), step.seq) == def.seq_order.end()) {
            def.seq_order.push_back(step.seq);
        }
        def.branch_groups[step.seq].seq = step.seq;
        def.branch_groups[step.seq].step_ids.push_back(kv.first);
    }
    std::sort(def.seq_order.begin(), def.seq_order.end());
    for (auto &kv : def.branch_groups) {
        auto &ids = kv.second.step_ids;
        std::sort(ids.begin(), ids.end(),
                  [&](const std::string &a, const std::string &b) { return step_id_less(def, a, b); });
        if (ids.size() <= 1) {
            kv.second.kind = SopBranchKind::None;
        } else {
            kv.second.kind = SopBranchKind::Select;
            for (const std::string &id : ids) {
                if (def.steps.at(id).branch_kind == SopBranchKind::Parallel) {
                    kv.second.kind = SopBranchKind::Parallel;
                    break;
                }
            }
        }
    }
}

std::string find_extend_neighbor(const SopDefinition &def, const std::string &extender_id) {
    const SopStep &ext = def.steps.at(extender_id);
    if (ext.extend == SopExtend::None) {
        return {};
    }

    std::string best_id;
    int best_seq = ext.extend == SopExtend::Previous ? -1 : INT_MAX;
    for (const auto &kv : def.steps) {
        if (kv.first == extender_id) {
            continue;
        }
        const SopStep &cand = kv.second;
        if (cand.variant != ext.variant || !same_step_type(ext, cand)) {
            continue;
        }
        if (ext.extend == SopExtend::Previous) {
            if (cand.seq < ext.seq && cand.seq > best_seq) {
                best_seq = cand.seq;
                best_id = kv.first;
            }
        } else if (ext.extend == SopExtend::Next) {
            if (cand.seq > ext.seq && cand.seq < best_seq) {
                best_seq = cand.seq;
                best_id = kv.first;
            }
        }
    }
    return best_id;
}

std::string resolve_extend_anchor(const std::map<std::string, std::string> &parent,
                                  const std::string &start) {
    std::string cur = start;
    std::vector<std::string> seen;
    while (parent.count(cur)) {
        if (std::find(seen.begin(), seen.end(), cur) != seen.end()) {
            return {}; /* cycle */
        }
        seen.push_back(cur);
        cur = parent.at(cur);
    }
    return cur;
}

void append_unique_paths(std::vector<std::string> &dst, const std::vector<std::string> &src) {
    for (const std::string &p : src) {
        if (std::find(dst.begin(), dst.end(), p) == dst.end()) {
            dst.push_back(p);
        }
    }
}

/* Absorb extend: previous|next steps into the neighbor of the same type
 * (role_slug + extension). Graph / path then show only the anchor node;
 * markdown bodies are concatenated (YAML frontmatter already stripped). */
void apply_step_extends(SopDefinition &def) {
    std::map<std::string, std::string> parent;
    for (const auto &kv : def.steps) {
        if (kv.second.extend == SopExtend::None) {
            continue;
        }
        const std::string neighbor = find_extend_neighbor(def, kv.first);
        if (neighbor.empty()) {
            continue;
        }
        parent[kv.first] = neighbor;
    }
    if (parent.empty()) {
        return;
    }

    std::map<std::string, std::vector<std::string>> extras;
    for (const auto &kv : parent) {
        const std::string anchor = resolve_extend_anchor(parent, kv.first);
        if (anchor.empty() || !def.steps.count(anchor) || !def.steps.count(kv.first)) {
            continue;
        }
        if (anchor == kv.first) {
            continue;
        }
        extras[anchor].push_back(kv.first);
    }

    for (auto &kv : extras) {
        auto &ext_ids = kv.second;
        std::sort(ext_ids.begin(), ext_ids.end(),
                  [&](const std::string &a, const std::string &b) { return step_id_less(def, a, b); });
        SopStep &anchor = def.steps.at(kv.first);
        for (const std::string &eid : ext_ids) {
            const SopStep &ext = def.steps.at(eid);
            if (!ext.body.empty()) {
                if (!anchor.body.empty() && anchor.body.back() != '\n') {
                    anchor.body.push_back('\n');
                }
                if (!anchor.body.empty()) {
                    anchor.body.append("\n");
                }
                anchor.body.append(ext.body);
            }
            append_unique_paths(anchor.output_paths, ext.output_paths);
            append_unique_paths(anchor.completion.files_exist, ext.completion.files_exist);
            if (ext.completion.wait_shell) {
                anchor.completion.wait_shell = true;
            }
        }
        for (const std::string &eid : ext_ids) {
            def.steps.erase(eid);
        }
    }

    rebuild_branch_groups(def);
}

/* Empty parents → all short ids of the previous seq in seq_order. */
void resolve_default_parents(SopDefinition &def) {
    for (size_t i = 0; i < def.seq_order.size(); i++) {
        if (i == 0) {
            continue;
        }
        const int prev_seq = def.seq_order[i - 1];
        const auto pit = def.branch_groups.find(prev_seq);
        if (pit == def.branch_groups.end()) {
            continue;
        }
        std::vector<std::string> prev_shorts;
        for (const std::string &pid : pit->second.step_ids) {
            prev_shorts.push_back(sop_short_id(def.steps.at(pid)));
        }
        if (prev_shorts.empty()) {
            continue;
        }
        const int seq = def.seq_order[i];
        const auto git = def.branch_groups.find(seq);
        if (git == def.branch_groups.end()) {
            continue;
        }
        for (const std::string &id : git->second.step_ids) {
            SopStep &step = def.steps.at(id);
            if (step.parents.empty()) {
                step.parents = prev_shorts;
            }
        }
    }
}

/* Steps may declare multiple parents in files; only hubs keep multi-parent.
 * Same parent set → reuse the same hub id. */
void synthesize_join_hubs(SopDefinition &def) {
    def.join_hubs.clear();
    std::map<std::string, std::string> key_to_hub;
    int hub_n = 0;
    for (auto &kv : def.steps) {
        auto &parents = kv.second.parents;
        if (parents.size() <= 1) {
            continue;
        }
        std::vector<std::string> sorted = parents;
        std::sort(sorted.begin(), sorted.end());
        sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
        std::string key;
        for (size_t i = 0; i < sorted.size(); i++) {
            if (i) {
                key.push_back(',');
            }
            key += sorted[i];
        }
        std::string hub_id;
        const auto it = key_to_hub.find(key);
        if (it != key_to_hub.end()) {
            hub_id = it->second;
        } else {
            hub_n++;
            hub_id = "hub" + std::to_string(hub_n);
            SopJoinHub hub;
            hub.id = hub_id;
            hub.parents = sorted;
            def.join_hubs.push_back(hub);
            key_to_hub[key] = hub_id;
        }
        parents.clear();
        parents.push_back(hub_id);
    }
}

namespace {

/* Load regular step files from dir into def. overwrite=false skips existing ids
 * (so common loads first, variant may override). */
void load_sop_steps_from_dir(SopDefinition &def, const std::string &dir, bool overwrite) {
    DIR *d = opendir(dir.c_str());
    if (!d) {
        return;
    }
    struct dirent *ent;
    while ((ent = readdir(d)) != nullptr) {
        if (ent->d_name[0] == '.') {
            continue;
        }
        const std::string path = dir + "/" + ent->d_name;
        struct stat st;
        if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
            continue;
        }
        auto step = parse_sop_file(path);
        if (!step) {
            continue;
        }
        const std::string id = sop_step_id(*step);
        if (def.steps.count(id) > 0) {
            if (!overwrite) {
                continue;
            }
            def.steps.erase(id);
        }
        def.steps.emplace(id, *step);
    }
    closedir(d);
}

} /* namespace */

SopDefinition load_sop_directory(const std::string &dir) {
    SopDefinition def;
    def.sop_dir = dir;

    /* suite/<name>/common/ is always merged (variant overrides same step id). */
    std::error_code ec;
    const fs::path variant = fs::absolute(dir, ec);
    if (!ec) {
        const fs::path common = variant.parent_path() / "common";
        if (fs::is_directory(common, ec)) {
            load_sop_steps_from_dir(def, common.string(), false);
        }
    }
    load_sop_steps_from_dir(def, dir, true);

    rebuild_branch_groups(def);
    apply_step_extends(def);
    resolve_default_parents(def);
    synthesize_join_hubs(def);
    return def;
}

