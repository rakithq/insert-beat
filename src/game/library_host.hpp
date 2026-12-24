// What the UI and the audio library both need from the game.
#pragma once

#include <cstddef>
#include <format>
#include <functional>
#include <new>
#include <string_view>

namespace insert_beat::game {

// The two libraries have the same allocator interface with their own type for
// the memory tag.
template <class Tag>
void* allocate(void* /*user_data*/, std::size_t size, std::size_t alignment, Tag /*tag*/) {
    return ::operator new(size, std::align_val_t{alignment}, std::nothrow);
}

template <class Tag>
void deallocate(void* /*user_data*/, void* memory, std::size_t /*size*/, std::size_t alignment,
                Tag /*tag*/) {
    ::operator delete(memory, std::align_val_t{alignment});
}

// Both libraries have the same fields in their diagnostics. The user data is
// the log of the game.
template <class Diagnostic> void report(void* user_data, const Diagnostic* diagnostic) {
    const auto& log = *static_cast<const std::function<void(std::string_view)>*>(user_data);
    log(std::format("{}:{}:{}: {}", std::string_view(diagnostic->file, diagnostic->file_length),
                    diagnostic->line, diagnostic->column,
                    std::string_view(diagnostic->message, diagnostic->message_length)));
}

} // namespace insert_beat::game
