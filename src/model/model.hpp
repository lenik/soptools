#ifndef MODEL_MODEL_HPP
#define MODEL_MODEL_HPP

#include "model/suite_schema.hpp"

#include <map>
#include <optional>
#include <string>
#include <vector>

enum class SopRole {
    Shell,
    Chat, /* formerly Gpt — ChatGPT */
    Code, /* formerly Codex */
    Figm, /* Figma Make — copy/paste like chat */
    AltCode,
    Other,
};

enum class SopStepKind {
    Shell,
    AiOutput,
    Manual,
};

enum class SopStepStatus {
    Pending,
    Running,
    Waiting,
    Complete,
    Error,
    User,
};

enum class SopBranchKind {
    None,
    Select,
    Parallel,
};

struct SopCompletionRule {
    std::vector<std::string> files_exist;
    bool wait_shell = false;
};

enum class SopFileLink {
    Default, /* resolve at save: inode on ext2/3/4, else copy */
    None,
    Inode,
    Sym,
};

enum class SopInteraction {
    None,   /* save only; no post-save dialog */
    Select, /* show rendered response / part picker after save */
};

struct SopAppendTo {
    std::string dest;    /* project-relative, e.g. sop/TUC.md */
    std::string pattern; /* glob against basename, e.g. TUC*.md */
    bool delete_src = false;
};

/* Merge this step into an adjacent step of the same type (role + extension). */
enum class SopExtend {
    None,
    Previous,
    Next,
};

struct SopStep {
    int seq = 0;
    /* Filename sort key only (a/k/z/…); no enablement meaning — use Require-*. */
    char variant = 'a';
    std::string role_slug;
    SopRole role = SopRole::Other;
    std::string name;
    std::string filename;
    std::string filepath;
    std::string extension;

    std::string title;
    std::string description;
    std::string body;
    SopStepKind kind = SopStepKind::Manual;
    SopExtend extend = SopExtend::None;
    /* Graph parents as short ids (`001a`); empty → default = prior seq all vars. */
    std::vector<std::string> parents;
    /* Enablement from suite schema config (Require-* attributes). */
    SopStepRequire require;

    std::string shell_script;
    std::vector<std::string> output_paths;
    SopCompletionRule completion;
    SopBranchKind branch_kind = SopBranchKind::None;

    /* .get headers (chat steps). */
    std::string save_as;
    SopFileLink file_link = SopFileLink::Default;
    std::vector<std::string> parse_formats;
    SopInteraction interaction = SopInteraction::None;
    std::vector<SopAppendTo> append_tos;

    SopStepStatus status = SopStepStatus::Pending;
    std::string status_message;
    bool user_marked_complete = false;

    std::string default_title() const;
    std::string display_title() const;
    std::string role_label() const;
    bool is_alt_branch() const;
    bool is_user() const;
    bool is_action() const;
    bool is_automatable() const;
    bool is_prompt_copy() const;
    bool is_chat_get() const;
    bool is_figm_get() const;
    bool is_paste_get() const; /* chat or figm .get (sopdlg --paste) */
    bool is_code() const;
    bool has_parse_format(const std::string &fmt) const;

    /* Compatibility aliases. */
    bool is_gpt_get() const { return is_chat_get(); }
    bool is_codex() const { return is_code(); }
};

struct SopBranchGroup {
    int seq = 0;
    SopBranchKind kind = SopBranchKind::Select;
    std::vector<std::string> step_ids;
};

/* Graph-only join: only hubs may list multiple parents. Steps with multi-parent
 * frontmatter are rewritten to parent a shared hub (same parent set → reuse). */
struct SopJoinHub {
    std::string id; /* hub1, hub2, … */
    std::vector<std::string> parents; /* short ids, sorted */
};

struct SopDefinition {
    std::string sop_dir;
    std::map<std::string, SopStep> steps;
    std::vector<int> seq_order;
    std::map<int, SopBranchGroup> branch_groups;
    std::vector<SopJoinHub> join_hubs;
};

struct SopRuntimeOptions {
    std::string project_dir;
    std::string sop_dir;
    /* Optional drop folder watched via inotify (Linux). Empty = disabled. */
    std::string stage_dir;
    int verbose = 0;
    bool gui = true;
    bool console = false;
    /* GUI: start with Batch mode on (-b / --batch). */
    bool batch = false;
    /* GUI: start with Copy title only on (-t / --title). */
    bool copy_title_only = false;
    /* View: ignored off, excluded on (-i / -E; defaults match menu). */
    bool show_ignored = false;
    bool show_excluded = true;
    /* CLI -D/--define NAME[=VALUE] for suite schema.json bits/enums (after status). */
    std::vector<std::pair<std::string, std::string>> config_defines;
    /* CLI -o/--origin STEP: start / Home reset point (`020`, `20`, `020a`, …). */
    std::string origin_ref;
};

SopRole parse_role_slug(const std::string &slug);
SopStepKind infer_step_kind(const SopStep &step);
std::string sop_step_id(const SopStep &step);
/* Compact id for parent refs: `001a` (seq + variant, no role). */
std::string sop_short_id(const SopStep &step);
std::string sop_short_id(int seq, char variant);
std::string humanize_name(const std::string &name);
std::string pad_role_slug(const std::string &slug);
std::string resolve_step_id_alias(const SopDefinition &def, const std::string &id);
/* Resolve short id (`001a`) to full step id (`001afigm`) in def, or empty. */
std::string find_step_id_by_short(const SopDefinition &def, const std::string &short_id);
/* Resolve origin ref: full id, short `020a`, or seq `020`/`20` → full step id. */
std::string resolve_origin_ref(const SopDefinition &def, const std::string &ref);
std::optional<SopStep> parse_sop_file(const std::string &path);
bool write_sop_file(const SopStep &step, const std::string &dir, std::string *error = nullptr);
SopDefinition load_sop_directory(const std::string &dir);
std::vector<std::string> build_active_step_order(
    const SopDefinition &def,
    const std::map<int, std::string> &active_branches,
    const std::map<std::string, bool> &excluded = {});

#endif /* MODEL_MODEL_HPP */
