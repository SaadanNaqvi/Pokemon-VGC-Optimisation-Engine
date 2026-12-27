#include "sim/engine_process.hpp"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>

extern char** environ;

namespace{
    // The same three steps as `pokemon-showdown simulate-battle`, without its slow rebuild check.
    constexpr const char* kLauncher =
        "const r=process.argv[1];"
        "const {BattleTextStream}=require(r+'/dist/sim/battle-stream.js');"
        "const S=require(r+'/dist/lib/streams');"
        "const b=new BattleTextStream({noCatch:true});S.stdin().pipeTo(b);b.pipeTo(S.stdout());";

    std::string errno_text(const std::string& what){
        return what + ": " + std::strerror(errno);
    }

    bool starts_with(const std::string& s, const char* prefix){
        return s.rfind(prefix, 0) == 0;
    }

    void close_fd(int& fd){
        if (fd >= 0) ::close(fd);
        fd = -1;
    }

    // Spawns argv with the given pipes; returns the pid or -1
    pid_t spawn_with_pipes(const std::vector<std::string>& args, int& write_fd, int& read_fd, bool merge_stderr){
        std::array<int, 2> to_child{}, from_child{};
        if (::pipe(to_child.data()) != 0) return -1;
        if (::pipe(from_child.data()) != 0){
            ::close(to_child[0]);
            ::close(to_child[1]);
            return -1;
        }

        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, to_child[0], STDIN_FILENO);
        posix_spawn_file_actions_adddup2(&actions, from_child[1], STDOUT_FILENO);
        if (merge_stderr) posix_spawn_file_actions_adddup2(&actions, from_child[1], STDERR_FILENO);
        else if (!std::getenv("VGC_SIM_DEBUG")) posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
        for (int fd : {to_child[0], to_child[1], from_child[0], from_child[1]}) posix_spawn_file_actions_addclose(&actions, fd);

        std::vector<char*> argv;
        for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);

        pid_t pid = -1;
        const int rc = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
        posix_spawn_file_actions_destroy(&actions);
        ::close(to_child[0]);
        ::close(from_child[1]);
        if (rc != 0){
            ::close(to_child[1]);
            ::close(from_child[0]);
            errno = rc;
            return -1;
        }
        write_fd = to_child[1];
        read_fd = from_child[0];
        return pid;
    }
}

Result<EngineProcess> EngineProcess::start(const std::string& showdown_dir){
    ::signal(SIGPIPE, SIG_IGN);
    std::error_code ec;
    const std::string absolute = std::filesystem::absolute(showdown_dir, ec).string();
    if (ec) return std::unexpected(Error{ErrorCode::Io, "bad engine path " + showdown_dir + ": " + ec.message()});

    EngineProcess p;
    p.pid_ = spawn_with_pipes({"node", "-e", kLauncher, absolute}, p.in_fd_, p.out_fd_, false);
    if (p.pid_ < 0) return std::unexpected(Error{ErrorCode::Io, errno_text("could not start node")});
    return p;
}

EngineProcess::EngineProcess(EngineProcess&& other) noexcept
    : pid_(other.pid_), in_fd_(other.in_fd_), out_fd_(other.out_fd_), buffer_(std::move(other.buffer_)), eof_(other.eof_){
    other.pid_ = -1;
    other.in_fd_ = -1;
    other.out_fd_ = -1;
}

EngineProcess& EngineProcess::operator=(EngineProcess&& other) noexcept{
    if (this == &other) return *this;
    stop();
    pid_ = other.pid_;
    in_fd_ = other.in_fd_;
    out_fd_ = other.out_fd_;
    buffer_ = std::move(other.buffer_);
    eof_ = other.eof_;
    other.pid_ = -1;
    other.in_fd_ = -1;
    other.out_fd_ = -1;
    return *this;
}

EngineProcess::~EngineProcess(){
    stop();
}

void EngineProcess::stop(){
    close_fd(in_fd_);
    close_fd(out_fd_);
    if (pid_ > 0){
        ::kill(pid_, SIGKILL);
        int status = 0;
        ::waitpid(pid_, &status, 0);
        pid_ = -1;
    }
}

Result<void> EngineProcess::send(std::string_view line){
    if (in_fd_ < 0) return std::unexpected(Error{ErrorCode::Io, "engine is not running"});
    std::string data(line);
    data += '\n';
    size_t written = 0;
    while (written < data.size()){
        const ssize_t n = ::write(in_fd_, data.data() + written, data.size() - written);
        if (n < 0){
            if (errno == EINTR) continue;
            return std::unexpected(Error{ErrorCode::Io, errno_text("could not write to the engine")});
        }
        written += static_cast<size_t>(n);
    }
    return {};
}

Result<std::optional<std::string>> EngineProcess::read_line(){
    while (true){
        const size_t newline = buffer_.find('\n');
        if (newline != std::string::npos){
            std::string line = buffer_.substr(0, newline);
            buffer_.erase(0, newline + 1);
            return line;
        }
        if (eof_) return std::optional<std::string>{};

        std::array<char, 65536> chunk;
        const ssize_t n = ::read(out_fd_, chunk.data(), chunk.size());
        if (n < 0){
            if (errno == EINTR) continue;
            return std::unexpected(Error{ErrorCode::Io, errno_text("could not read from the engine")});
        }
        if (n == 0){
            eof_ = true;
            if (buffer_.empty()) return std::optional<std::string>{};
            std::string rest = std::move(buffer_);
            buffer_.clear();
            return rest;
        }
        buffer_.append(chunk.data(), static_cast<size_t>(n));
    }
}

bool EngineProcess::readable_within(int milliseconds){
    if (buffer_.find('\n') != std::string::npos || eof_) return true;
    pollfd fd{out_fd_, POLLIN, 0};
    return ::poll(&fd, 1, milliseconds) > 0;
}

// A message ends at a blank line. After `|split|pN` come a secret and a public line, and the
// public one can be empty: that blank line only ends the message if no more log lines follow it.
Result<std::optional<EngineMessage>> EngineProcess::read_message(){
    EngineMessage message;
    bool have_header = false;
    int split_remaining = 0;

    while (true){
        const auto read = read_line();
        if (!read) return std::unexpected(read.error());
        if (!*read) return have_header ? std::optional<EngineMessage>{message} : std::optional<EngineMessage>{};
        const std::string& line = **read;

        if (!have_header){
            if (line.empty()) continue;
            if (line == "update") message.kind = EngineMessage::Kind::Update;
            else if (line == "sideupdate") message.kind = EngineMessage::Kind::SideUpdate;
            else if (line == "end") message.kind = EngineMessage::Kind::End;
            else return std::unexpected(Error{ErrorCode::Parse, "unexpected engine output '" + line + "'"});
            have_header = true;
            continue;
        }

        if (split_remaining > 0){
            if (split_remaining == 1 && line.empty()){
                bool continues = false;
                if (readable_within(100)){
                    const auto next = read_line();
                    if (!next) return std::unexpected(next.error());
                    if (*next){
                        continues = starts_with(**next, "|");
                        buffer_ = **next + "\n" + buffer_;
                    }
                }
                if (!continues) return std::optional<EngineMessage>{message};
            }
            message.lines.push_back(line);
            --split_remaining;
            continue;
        }
        if (line.empty()) return std::optional<EngineMessage>{message};

        if (message.kind == EngineMessage::Kind::SideUpdate && message.side.empty() && !starts_with(line, "|")){
            message.side = line;
            continue;
        }
        message.lines.push_back(line);
        if (starts_with(line, "|split|")) split_remaining = 2;
    }
}

Result<void> validate_team(const std::string& showdown_dir, const std::string& format_id, const std::string& packed_team){
    int write_fd = -1, read_fd = -1;
    const pid_t pid = spawn_with_pipes({"node", showdown_dir + "/pokemon-showdown", "validate-team", "--skip-build", format_id}, write_fd, read_fd, true);
    if (pid < 0) return std::unexpected(Error{ErrorCode::Io, errno_text("could not start node")});

    ::signal(SIGPIPE, SIG_IGN);
    const std::string input = packed_team + "\n";
    size_t written = 0;
    while (written < input.size()){
        const ssize_t n = ::write(write_fd, input.data() + written, input.size() - written);
        if (n <= 0) break;
        written += static_cast<size_t>(n);
    }
    ::close(write_fd);

    std::string output;
    std::array<char, 4096> chunk;
    while (true){
        const ssize_t n = ::read(read_fd, chunk.data(), chunk.size());
        if (n <= 0) break;
        output.append(chunk.data(), static_cast<size_t>(n));
    }
    ::close(read_fd);

    int status = 0;
    ::waitpid(pid, &status, 0);
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return {};
    return std::unexpected(Error{ErrorCode::Format, "team is not legal in " + format_id + (output.empty() ? "" : ": " + output)});
}
