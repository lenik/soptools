/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#define _POSIX_C_SOURCE 200809L

#include "engine/engine.hpp"
#include "engine/project.hpp"
#include "util/paths.hpp"

#include "config.h"

#include <array>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace fs = std::filesystem;

bool SopEngine::is_shell_running(const std::string &step_id) const {
    std::lock_guard<std::mutex> lock(shell_mu_);
    auto it = shell_runs_.find(step_id);
    return it != shell_runs_.end() && it->second && it->second->running;
}

namespace {

std::string shell_path_prefix(const std::string &source_root) {
    const std::string extension_bash = resolve_extension_bash_dir(source_root);
    const char *old_path = getenv("PATH");
    return extension_bash + ":" + (old_path && old_path[0] ? old_path : "/usr/bin:/bin");
}

std::string shell_env_prefix(const std::string &project_dir, const std::string &sop_dir,
                             const std::string &step_id, int loglevel, const std::string &path_value,
                             const std::string &mode, const std::string &fifo_path) {
    std::ostringstream env_prefix;
    const fs::path suite_dir = fs::path(sop_dir).lexically_normal().parent_path();
    env_prefix << "cd " << shell_single_quote(project_dir)
               << " && PATH=" << shell_single_quote(path_value)
               << " SOP_PROJECT_DIR=" << shell_single_quote(project_dir)
               << " SOP_DIR=" << shell_single_quote(sop_dir)
               << " SOP_SUITE_DIR=" << shell_single_quote(suite_dir.string())
               << " SOP_STEP_ID=" << shell_single_quote(step_id)
               << " SOP_LOGLEVEL=" << loglevel << " LOGLEVEL=" << loglevel
               << " SOP_SHELL_MODE=" << shell_single_quote(mode) << " ";
    if (!fifo_path.empty()) {
        env_prefix << "SOP_PROGRESS_FIFO=" << shell_single_quote(fifo_path) << " ";
    }
    return env_prefix.str();
}

} /* namespace */

void SopEngine::apply_shell_prechecks() {
    for (const auto &kv : def_.steps) {
        const SopStep &step = kv.second;
        if (step.kind != SopStepKind::Shell || step.shell_script.empty()) {
            continue;
        }
        if (is_config_ignored(kv.first)) {
            continue;
        }
        const int rc = run_shell_precheck(kv.first);
        if (rc != 0) {
            excluded_steps_[kv.first] = true;
            log(1, "shell precheck excluded " + kv.first + " (exit " + std::to_string(rc) + ")");
        }
    }
}

int SopEngine::run_shell_precheck(const std::string &step_id) {
    if (!def_.steps.count(step_id)) {
        return 1;
    }
    const SopStep &step = def_.steps.at(step_id);
    if (step.shell_script.empty()) {
        return 0;
    }

#ifdef SOURCE_ROOT
    const std::string source_root = SOURCE_ROOT;
#else
    const std::string source_root;
#endif
    const std::string path_value = shell_path_prefix(source_root);
    const std::string script_path = step.filepath;
    const bool run_file = script_path.size() >= 3 &&
                          script_path.compare(script_path.size() - 3, 3, ".sh") == 0;

    std::string cmd =
        shell_env_prefix(opts_.project_dir, opts_.sop_dir, step_id, opts_.verbose, path_value,
                         "precheck", {});
    if (run_file) {
        cmd += "bash -- " + shell_single_quote(script_path);
    } else {
        std::string wrapped = ". sop-script\n" + step.shell_script;
        if (wrapped.find("sop_shell_entry") == std::string::npos) {
            wrapped += "\nsop_shell_entry\n";
        }
        cmd += "bash -lc " + shell_single_quote(wrapped);
    }

    int pipefd[2] = {-1, -1};
    if (::pipe(pipefd) != 0) {
        log(0, "shell precheck pipe failed for " + step_id);
        return 1;
    }
    const pid_t child = fork();
    if (child < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        log(0, "shell precheck fork failed for " + step_id);
        return 1;
    }
    if (child == 0) {
        close(pipefd[0]);
        if (dup2(pipefd[1], STDOUT_FILENO) < 0 || dup2(pipefd[1], STDERR_FILENO) < 0) {
            _exit(127);
        }
        if (pipefd[1] != STDOUT_FILENO && pipefd[1] != STDERR_FILENO) {
            close(pipefd[1]);
        }
        execl("/bin/bash", "bash", "-c", cmd.c_str(), static_cast<char *>(nullptr));
        _exit(127);
    }
    close(pipefd[1]);
    /* Drain output so a chatty precheck cannot fill the pipe and block. */
    std::array<char, 1024> buf{};
    while (read(pipefd[0], buf.data(), buf.size()) > 0) {
    }
    close(pipefd[0]);

    int status = 0;
    if (waitpid(child, &status, 0) < 0) {
        log(0, "shell precheck wait failed for " + step_id);
        return 1;
    }
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return 128 + WTERMSIG(status);
    }
    return 1;
}

double SopEngine::shell_progress_pct(const std::string &step_id) const {
    std::lock_guard<std::mutex> lock(shell_mu_);
    auto it = shell_runs_.find(step_id);
    if (it == shell_runs_.end() || !it->second) {
        return -1.0;
    }
    return it->second->progress_pct;
}

std::string SopEngine::shell_progress_label(const std::string &step_id) const {
    std::lock_guard<std::mutex> lock(shell_mu_);
    auto it = shell_runs_.find(step_id);
    if (it == shell_runs_.end() || !it->second) {
        return {};
    }
    return it->second->progress_label;
}

bool SopEngine::run_shell(const std::string &step_id) {
    if (!def_.steps.count(step_id)) {
        return false;
    }
    SopStep &step = def_.steps[step_id];
    if (step.shell_script.empty()) {
        log(0, "no shell script for " + step_id);
        return false;
    }
    if (is_shell_running(step_id)) {
        log(1, "shell already running for " + step_id);
        return false;
    }

    auto run = std::make_shared<SopShellRun>();
    {
        std::lock_guard<std::mutex> lock(shell_mu_);
        shell_runs_[step_id] = run;
    }

    step.status = SopStepStatus::Running;
    step.status_message = "starting shell";
    log(1, "running shell for " + step_id);
    notify_changed();

    const std::string project_dir = opts_.project_dir;
    const std::string sop_dir = opts_.sop_dir;
    const int loglevel = opts_.verbose;
    const std::string script_path = step.filepath;
    const bool run_file = script_path.size() >= 3 &&
                          script_path.compare(script_path.size() - 3, 3, ".sh") == 0;

    std::thread([this, step_id, run, script = step.shell_script, project_dir, sop_dir, loglevel,
                 script_path, run_file]() {
        run->running = true;

#ifdef SOURCE_ROOT
        const std::string source_root = SOURCE_ROOT;
#else
        const std::string source_root;
#endif
        const std::string path_value = shell_path_prefix(source_root);
        const std::string extension_bash = resolve_extension_bash_dir(source_root);

        /* Named pipe for script set_progress <-> sopwin (this script only). */
        char fifo_tmpl[] = "/tmp/sop-progress-XXXXXX";
        const int fifo_dir_fd = mkstemp(fifo_tmpl);
        std::string fifo_path;
        int fifo_hold_fd = -1;
        if (fifo_dir_fd >= 0) {
            close(fifo_dir_fd);
            unlink(fifo_tmpl);
            fifo_path = std::string(fifo_tmpl) + ".fifo";
            if (mkfifo(fifo_path.c_str(), 0600) == 0) {
                /* Keep RDWR open so writers do not block/fail when we are between reads. */
                fifo_hold_fd = open(fifo_path.c_str(), O_RDWR | O_CLOEXEC);
                run->progress_fifo = fifo_path;
            } else {
                fifo_path.clear();
            }
        }

        std::thread progress_reader;
        if (fifo_hold_fd >= 0) {
            progress_reader = std::thread([this, step_id, run, fifo_hold_fd]() {
                std::string pending;
                std::array<char, 256> buf{};
                for (;;) {
                    fd_set rfds;
                    FD_ZERO(&rfds);
                    FD_SET(fifo_hold_fd, &rfds);
                    timeval tv{};
                    tv.tv_sec = 0;
                    tv.tv_usec = 200000; /* 200ms */
                    const int ready = select(fifo_hold_fd + 1, &rfds, nullptr, nullptr, &tv);
                    if (ready > 0 && FD_ISSET(fifo_hold_fd, &rfds)) {
                        const ssize_t n = read(fifo_hold_fd, buf.data(), buf.size());
                        if (n > 0) {
                            pending.append(buf.data(), static_cast<size_t>(n));
                        } else if (n == 0 && !run->running) {
                            break;
                        } else if (n < 0 && errno != EINTR && errno != EAGAIN) {
                            break;
                        }
                    } else if (ready < 0 && errno != EINTR) {
                        break;
                    }

                    size_t pos;
                    while ((pos = pending.find('\n')) != std::string::npos) {
                        std::string line = pending.substr(0, pos);
                        pending.erase(0, pos + 1);
                        if (line.rfind("progress ", 0) != 0) {
                            continue;
                        }
                        std::string value = line.substr(9);
                        while (!value.empty() &&
                               (value.back() == '%' || value.back() == ' ' || value.back() == '\r')) {
                            value.pop_back();
                        }
                        char *end = nullptr;
                        const double pct = std::strtod(value.c_str(), &end);
                        if (end == value.c_str()) {
                            continue;
                        }
                        double clamped = pct;
                        if (clamped < 0) {
                            clamped = 0;
                        }
                        if (clamped > 100) {
                            clamped = 100;
                        }
                        {
                            std::lock_guard<std::mutex> lock(shell_mu_);
                            run->progress_pct = clamped;
                            char label[32];
                            if (clamped == static_cast<double>(static_cast<int>(clamped))) {
                                std::snprintf(label, sizeof(label), "%d%%", static_cast<int>(clamped));
                            } else {
                                std::snprintf(label, sizeof(label), "%.2f%%", clamped);
                            }
                            run->progress_label = label;
                            auto sit = def_.steps.find(step_id);
                            if (sit != def_.steps.end()) {
                                sit->second.status_message = std::string("progress ") + label;
                            }
                        }
                        notify_changed();
                    }

                    if (!run->running && pending.empty()) {
                        break;
                    }
                }
            });
        }

        std::string cmd =
            shell_env_prefix(project_dir, sop_dir, step_id, loglevel, path_value, "run", fifo_path);
        if (run_file) {
            cmd += "bash -- " + shell_single_quote(script_path);
            run->log += "$ cd " + project_dir + "\n";
            run->log += "$ # PATH includes " + extension_bash + "\n";
            run->log += "$ # SOP_SHELL_MODE=run\n";
            if (!fifo_path.empty()) {
                run->log += "$ # SOP_PROGRESS_FIFO=" + fifo_path + "\n";
            }
            run->log += "$ bash -- " + script_path + "\n";
        } else {
            std::string wrapped = ". sop-script\n" + script;
            if (wrapped.find("sop_shell_entry") == std::string::npos) {
                wrapped += "\nsop_shell_entry\n";
            }
            cmd += "bash -lc " + shell_single_quote(wrapped);
            run->log += "$ cd " + project_dir + "\n";
            run->log += "$ # PATH includes " + extension_bash + "\n";
            run->log += "$ # SOP_SHELL_MODE=run\n";
            run->log += script;
            if (!script.empty() && script.back() != '\n') {
                run->log += "\n";
            }
        }

        int pipefd[2] = {-1, -1};
        FILE *out = nullptr;
        pid_t child = -1;
        if (::pipe(pipefd) != 0) {
            run->log += "failed to create pipe\n";
            run->exit_code = 127;
        } else {
            child = fork();
            if (child < 0) {
                run->log += "failed to fork shell\n";
                run->exit_code = 127;
                close(pipefd[0]);
                close(pipefd[1]);
            } else if (child == 0) {
                /* Own process group so Stop can kill the whole tree. */
                setpgid(0, 0);
                close(pipefd[0]);
                if (dup2(pipefd[1], STDOUT_FILENO) < 0 || dup2(pipefd[1], STDERR_FILENO) < 0) {
                    _exit(127);
                }
                if (pipefd[1] != STDOUT_FILENO && pipefd[1] != STDERR_FILENO) {
                    close(pipefd[1]);
                }
                execl("/bin/bash", "bash", "-c", cmd.c_str(), static_cast<char *>(nullptr));
                _exit(127);
            } else {
                setpgid(child, child);
                close(pipefd[1]);
                pipefd[1] = -1;
                run->pid = child;
                out = fdopen(pipefd[0], "r");
                if (!out) {
                    close(pipefd[0]);
                    pipefd[0] = -1;
                    kill(-child, SIGTERM);
                    int st = 0;
                    waitpid(child, &st, 0);
                    run->log += "failed to start shell\n";
                    run->exit_code = 127;
                    run->pid = -1;
                }
            }
        }

        if (out) {
            std::array<char, 4096> buf{};
            while (!run->stop_requested &&
                   fgets(buf.data(), static_cast<int>(buf.size()), out) != nullptr) {
                run->log += buf.data();
            }
            if (run->stop_requested && run->pid > 0) {
                kill(-run->pid, SIGTERM);
            }
            fclose(out);
            out = nullptr;
            int status = 0;
            if (waitpid(child, &status, 0) < 0) {
                run->exit_code = 127;
            } else if (WIFEXITED(status)) {
                run->exit_code = WEXITSTATUS(status);
            } else if (WIFSIGNALED(status)) {
                run->exit_code = 128 + WTERMSIG(status);
                if (run->stop_requested) {
                    run->log += "\n[stopped]\n";
                }
            } else {
                run->exit_code = 1;
            }
            run->pid = -1;
        }
        run->running = false;

        if (fifo_hold_fd >= 0) {
            close(fifo_hold_fd);
            fifo_hold_fd = -1;
        }
        if (progress_reader.joinable()) {
            progress_reader.join();
        }
        if (!fifo_path.empty()) {
            unlink(fifo_path.c_str());
        }

        ensure_sop_config_dirs(project_dir, sop_dir);
        const std::string log_path = sop_step_log_path(project_dir, sop_dir, step_id);
        std::ofstream log_out(log_path, std::ios::trunc);
        if (log_out) {
            log_out << run->log;
        }
        log(1, "shell finished for " + step_id + " exit=" + std::to_string(run->exit_code));
        notify_changed();
    }).detach();

    return true;
}

void SopEngine::stop_shell(const std::string &step_id) {
    std::shared_ptr<SopShellRun> run;
    {
        std::lock_guard<std::mutex> lock(shell_mu_);
        auto it = shell_runs_.find(step_id);
        if (it == shell_runs_.end() || !it->second || !it->second->running) {
            return;
        }
        run = it->second;
    }
    run->stop_requested = true;
    pending_advance_ = false;
    if (auto_run_state_ == SopAutoRunState::Running) {
        auto_run_state_ = SopAutoRunState::Paused;
    }
    if (run->pid > 0) {
        kill(-run->pid, SIGTERM);
    }
    log(1, "stopping shell for " + step_id);
    notify_changed();
}

