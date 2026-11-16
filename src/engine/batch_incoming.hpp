#ifndef ENGINE_BATCH_INCOMING_HPP
#define ENGINE_BATCH_INCOMING_HPP

#include "model/model.hpp"

#include <string>

/* Quiet-mode drop directory for chat responses / Append-To attachments. */
constexpr const char *kSopIncomingDir = "/tmp/incoming";

struct SopBatchIncomingResult {
    bool ready = false; /* at least one consumable file was present */
    bool ok = false;
    std::string response_text;
    std::string message;
    int append_count = 0;
    int response_files = 0;
};

bool ensure_sop_incoming_dir(std::string *err = nullptr);

/*
 * If /tmp/incoming has a response body and/or Append-To matches for this step,
 * consume them (append + optional delete) and return the response text.
 * Does not call Save-As / save_gpt_response — caller applies those.
 */
SopBatchIncomingResult try_consume_sop_incoming(const std::string &project_dir,
                                                const SopStep &step);

#endif /* ENGINE_BATCH_INCOMING_HPP */
