/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "engine/batch_incoming.hpp"
#include "engine/stage_files.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string read_file(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return {};
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool append_file(const fs::path &path, const std::string &text) {
    std::error_code ec;
    if (path.has_parent_path()) {
        fs::create_directories(path.parent_path(), ec);
    }
    const bool exists = fs::exists(path, ec);
    std::ofstream out(path, std::ios::binary | std::ios::app);
    if (!out) {
        return false;
    }
    if (exists && !text.empty()) {
        out << "\n";
    }
    out << text;
    return static_cast<bool>(out);
}

std::string lower_ext(const fs::path &p) {
    std::string e = p.extension().string();
    for (char &c : e) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return e;
}

bool looks_like_text_response(const fs::path &p) {
    const std::string e = lower_ext(p);
    return e == ".md" || e == ".txt" || e == ".markdown" || e == ".out" || e == ".get" || e.empty();
}

const SopAppendTo *match_append(const SopStep &step, const std::string &basename) {
    const std::string norm = normalize_stage_basename(basename);
    for (const auto &r : step.append_tos) {
        if (match_simple_glob(r.pattern, basename) || match_simple_glob(r.pattern, norm)) {
            return &r;
        }
    }
    return nullptr;
}

std::string save_as_basename(const SopStep &step) {
    if (step.save_as.empty()) {
        return {};
    }
    return fs::path(step.save_as).filename().string();
}

} /* namespace */

bool ensure_sop_incoming_dir(std::string *err) {
    std::error_code ec;
    fs::create_directories(kSopIncomingDir, ec);
    if (ec) {
        if (err) {
            *err = ec.message();
        }
        return false;
    }
    return true;
}

SopBatchIncomingResult try_consume_sop_incoming(const std::string &project_dir,
                                                const SopStep &step) {
    SopBatchIncomingResult out;
    std::error_code ec;
    if (!fs::is_directory(kSopIncomingDir, ec)) {
        out.message = "no /tmp/incoming directory";
        return out;
    }

    std::vector<fs::directory_entry> entries;
    for (const auto &entry : fs::directory_iterator(kSopIncomingDir, ec)) {
        if (ec) {
            break;
        }
        if (!entry.is_regular_file(ec)) {
            continue;
        }
        entries.push_back(entry);
    }
    if (entries.empty()) {
        out.message = "/tmp/incoming is empty";
        return out;
    }

    /* Prefer Save-As basename, then response.*, then first text-like file. */
    const std::string want = save_as_basename(step);
    fs::path response_path;
    auto pick = [&](const auto &pred) {
        for (const auto &e : entries) {
            if (pred(e.path())) {
                response_path = e.path();
                return true;
            }
        }
        return false;
    };
    if (!want.empty()) {
        pick([&](const fs::path &p) {
            return p.filename().string() == want ||
                   normalize_stage_basename(p.filename().string()) == want;
        });
    }
    if (response_path.empty()) {
        pick([](const fs::path &p) {
            const std::string n = p.filename().string();
            return n == "response.md" || n == "response.txt" || n == "response.out" ||
                   n == "response.markdown";
        });
    }
    if (response_path.empty()) {
        pick([](const fs::path &p) { return looks_like_text_response(p); });
    }

    std::vector<fs::path> to_remove;
    if (!response_path.empty()) {
        out.response_text = read_file(response_path);
        out.response_files = 1;
        to_remove.push_back(response_path);
        out.ready = true;
    }

    for (const auto &e : entries) {
        const fs::path path = e.path();
        if (!response_path.empty() && path == response_path) {
            continue;
        }
        const std::string base = path.filename().string();
        const SopAppendTo *rule = match_append(step, base);
        if (!rule) {
            continue;
        }
        const std::string content = read_file(path);
        fs::path dest = fs::path(project_dir) / rule->dest;
        if (!append_file(dest, content)) {
            out.message = "failed to append to " + rule->dest;
            return out;
        }
        out.append_count++;
        out.ready = true;
        if (rule->delete_src) {
            to_remove.push_back(path);
        } else {
            to_remove.push_back(path); /* always clear incoming after consume */
        }
    }

    if (!out.ready) {
        out.message = "/tmp/incoming has files but none match Save-As / response / Append-To";
        return out;
    }

    for (const auto &p : to_remove) {
        fs::remove(p, ec);
    }

    out.ok = !out.response_text.empty() || out.append_count > 0 || out.response_files > 0;
    if (out.response_text.empty() && out.append_count > 0 && out.response_files == 0) {
        /* Attachment-only drop: allow empty body when Append-To matched. */
        out.ok = true;
    }
    out.message = "consumed " + std::to_string(out.response_files) + " response + " +
                  std::to_string(out.append_count) + " Append-To from /tmp/incoming";
    return out;
}
