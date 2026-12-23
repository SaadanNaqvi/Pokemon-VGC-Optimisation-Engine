#pragma once

#include <string>
#include <expected>

enum class ErrorCode{
    Io,
    Network, 
    Parse,
    Format 
};

struct Error{
    ErrorCode code;
    std::string message;
};

template <class T> 
using Result = std::expected<T, Error>;