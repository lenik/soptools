#ifndef ENGINE_ENGINE_HPP
#define ENGINE_ENGINE_HPP

#include "model/model.hpp"
#include "model/suite_schema.hpp"
#include "engine/gpt_response.hpp"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <sys/types.h>

struct SopWrittenFile {
    std::string relative_path;
    std::string absolute_path;
};

struct SopApplyResult {
    bool ok = false;
    std::vector<SopWrittenFile> files;
    std::vector<std::string> dynamic_step_files;
    std::string message;
};

struct SopShellRun {
    bool running = false;
    int exit_code = -1;
    /* -1 = unknown; otherwise 0..100 from script set_progress (not session %). */
    double progress_pct = -1.0;
    std::string progress_label;
    std::string log;
    std::string progress_fifo;
    pid_t pid = -1;
    std::atomic<bool> stop_requested{false};
};

enum class SopAutoRunState {
    Idle,
    Running,
    Paused,
};

using SopLogFn = std::function<void(int level, const std::string &message)>;
using SopNotifyFn = std::function<void()>;

class SopEngine {
public:
    explicit SopEngine(SopRuntimeOptions opts);

    SopRuntimeOptions &options() { return opts_; }
    const SopRuntimeOptions &options() const { return opts_; }
    SopDefinition &definition() { return def_; }
    const SopDefinition &definition() const { return def_; }

    void set_log_fn(SopLogFn fn) { log_fn_ = std::move(fn); }
    void set_notify_fn(SopNotifyFn fn) { notify_fn_ = std::move(fn); }

    bool load_sop();
    bool reload_sop(const std::string &sop_dir);
    void set_project_dir(const std::string &project_dir);
    void reset_session_defaults();
    void refresh_step_order();
    const std::vector<std::string> &active_steps() const { return active_steps_; }
    const std::map<int, std::string> &active_branches() const { return active_branches_; }
    const std::map<std::string, bool> &excluded_steps() const { return excluded_steps_; }

    const SopSuiteSchema &suite_schema() const { return schema_; }
    const SopConfigState &suite_config() const { return config_; }
    void set_suite_enum(const std::string &name, const std::string &value);
    void set_suite_bit(const std::string &name, bool on);
    void reset_suite_config_defaults();
    /* Replace config (e.g. from sop/status); no notify. */
    void replace_suite_config(const SopConfigState &cfg);
    /* Re-apply Require-* vs current config → exclusions / active branches. */
    void apply_suite_config();
    /* Apply opts_.config_defines (-D/--define) over current config. false if unknown. */
    bool apply_runtime_config_defines();

    SopStep *step_at(size_t index);
    const SopStep *step_at(size_t index) const;
    size_t current_index() const { return current_index_; }
    void set_current_index(size_t index);
    std::string current_step_id() const;
    void set_current_step_id(const std::string &step_id);
    /* Apply opts_.origin_ref as current location; true if applied or origin empty. */
    bool apply_origin_start();
    /* Jump to origin (or first active step). */
    bool reset_process_to_origin();

    bool is_included(const std::string &step_id) const;
    bool is_excluded(const std::string &step_id) const;
    /* Require-* not met (config-ignored). Distinct from choice-excluded. */
    bool is_config_ignored(const std::string &step_id) const;
    /* On a Select group and not the active choice (and not config-ignored). */
    bool is_choice_excluded(const std::string &step_id) const;
    void set_step_excluded(const std::string &step_id, bool excluded);

    bool activate_branch(int seq, const std::string &step_id);
    bool can_advance() const;
    bool advance();
    bool retreat();
    bool try_advance_with_run();
    bool execute_current(bool force);
    bool execute_step(const std::string &step_id, bool force);

    void poll_completion();
    SopApplyResult apply_ai_output(const std::string &step_id, const std::string &text);
    SopApplyResult apply_gpt_save_result(const std::string &step_id, const SopGptSaveResult &saved);
    bool run_shell(const std::string &step_id);
    void stop_shell(const std::string &step_id);
    bool is_shell_running(const std::string &step_id) const;
    /* Returns shell progress percent for step_id, or -1 if unknown/not running. */
    double shell_progress_pct(const std::string &step_id) const;
    std::string shell_progress_label(const std::string &step_id) const;
    /* Sync: run script precheck(); 0 = ok to run, nonzero = don't run. */
    int run_shell_precheck(const std::string &step_id);

    void mark_complete(const std::string &step_id, bool complete);
    bool is_complete(const std::string &step_id) const;
    bool is_started(const std::string &step_id) const;

    SopAutoRunState auto_run_state() const { return auto_run_state_; }
    void start_auto_run();
    void pause_auto_run();
    void tick_auto_run();

    /* Write <project>/sop/status (no-op while a status load is in progress). */
    void persist_project_status();
    void begin_status_load();
    void end_status_load();

    void log(int level, const std::string &message) const;

private:
    SopRuntimeOptions opts_;
    SopDefinition def_;
    SopSuiteSchema schema_;
    SopConfigState config_;
    std::map<int, std::string> active_branches_;
    std::map<std::string, bool> excluded_steps_;
    std::vector<std::string> active_steps_;
    size_t current_index_ = 0;
    SopAutoRunState auto_run_state_ = SopAutoRunState::Idle;
    bool pending_advance_ = false;
    bool suppress_persist_ = false;
    SopLogFn log_fn_;
    SopNotifyFn notify_fn_;
    mutable std::mutex shell_mu_;
    std::map<std::string, std::shared_ptr<SopShellRun>> shell_runs_;

    void update_step_status(SopStep &step);
    void check_pending_advance();
    bool file_exists(const std::string &rel) const;
    std::string project_path(const std::string &rel) const;
    void maybe_add_dynamic_steps(const std::vector<std::string> &paths);
    void notify_changed() const;
    /* After Require-* / Select: exclude shells whose precheck() fails. */
    void apply_shell_prechecks();
};

#endif /* ENGINE_ENGINE_HPP */
