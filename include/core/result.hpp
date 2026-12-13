#pragma once
// Error propagation without exceptions: Status (success or Error) and Result<T> (value or Error).
#include <string>
#include <utility>

namespace ue::core {

enum class ErrorCode { Ok = 0, InvalidArgument, NotFound, ParseError, IoError, InvalidState, OutOfRange, AlreadyExists, Unsupported, Internal };

inline const char* ToString(ErrorCode c) {
    switch (c) {
        case ErrorCode::Ok: return "Ok";
        case ErrorCode::InvalidArgument: return "InvalidArgument";
        case ErrorCode::NotFound: return "NotFound";
        case ErrorCode::ParseError: return "ParseError";
        case ErrorCode::IoError: return "IoError";
        case ErrorCode::InvalidState: return "InvalidState";
        case ErrorCode::OutOfRange: return "OutOfRange";
        case ErrorCode::AlreadyExists: return "AlreadyExists";
        case ErrorCode::Unsupported: return "Unsupported";
        case ErrorCode::Internal: return "Internal";
    }
    return "Unknown";
}

struct Error {
    ErrorCode code = ErrorCode::Ok;
    std::string message;
    int line = 0;  // 1-based source line for parse errors, 0 when not applicable
    std::string ToString() const {
        std::string s = std::string(ue::core::ToString(code)) + ": " + message;
        if (line > 0) s = "line " + std::to_string(line) + ": " + s;
        return s;
    }
};

class Status {
public:
    Status() = default;
    Status(ErrorCode c, std::string msg, int line = 0) : err_{c, std::move(msg), line} {}
    static Status Ok() { return Status(); }
    bool ok() const { return err_.code == ErrorCode::Ok; }
    explicit operator bool() const { return ok(); }
    const Error& error() const { return err_; }
    std::string ToString() const { return ok() ? "Ok" : err_.ToString(); }
private:
    Error err_;
};

template <class T>
class Result {
public:
    Result(T v) : value_(std::move(v)), has_(true) {}                 // NOLINT: implicit by design
    Result(Status failure) : status_(std::move(failure)) {}           // NOLINT
    Result(ErrorCode c, std::string msg, int line = 0) : status_(c, std::move(msg), line) {}
    bool ok() const { return has_; }
    explicit operator bool() const { return has_; }
    const Status& status() const { return status_; }
    // Precondition: ok(). Callers must check first; a failed Result holds a default-constructed T.
    T& value() { return value_; }
    const T& value() const { return value_; }
    T ValueOr(T fallback) const { return has_ ? value_ : std::move(fallback); }
private:
    T value_{};
    Status status_;
    bool has_ = false;
};

}  // namespace ue::core
