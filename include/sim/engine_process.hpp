#pragma once

#include <sys/types.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common/error_handler.hpp"

// One message from the engine: `update` (public log), `sideupdate` (a request or error for one
// player) or `end`.
struct EngineMessage{
    enum class Kind{ Update, SideUpdate, End };

    Kind kind = Kind::Update;
    std::string side;
    std::vector<std::string> lines;
};

// Showdown's battle engine running as a child process: commands go in on stdin, protocol
// messages come out on stdout. One process plays one battle.
class EngineProcess{
    public:
        // showdown_dir is the built pokemon-showdown checkout (sim/vendor/pokemon-showdown)
        [[nodiscard]]
        static Result<EngineProcess> start(const std::string& showdown_dir);

        EngineProcess(const EngineProcess&) = delete;
        EngineProcess& operator=(const EngineProcess&) = delete;
        EngineProcess(EngineProcess&& other) noexcept;
        EngineProcess& operator=(EngineProcess&& other) noexcept;
        ~EngineProcess();

        [[nodiscard]]
        Result<void> send(std::string_view line);

        // nullopt when the engine has exited
        [[nodiscard]]
        Result<std::optional<EngineMessage>> read_message();

        void stop();

    private:
        EngineProcess() = default;

        [[nodiscard]]
        Result<std::optional<std::string>> read_line();

        // Whether a line can be read within the timeout (a buffered line counts)
        [[nodiscard]]
        bool readable_within(int milliseconds);

        pid_t pid_ = -1;
        int in_fd_ = -1;
        int out_fd_ = -1;
        std::string buffer_;
        bool eof_ = false;
};

// Runs `pokemon-showdown validate-team` once; ok when the packed team is legal in the format.
[[nodiscard]]
Result<void> validate_team(const std::string& showdown_dir, const std::string& format_id, const std::string& packed_team);
