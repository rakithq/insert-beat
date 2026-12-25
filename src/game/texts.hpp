// The texts of one language.
#pragma once

#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace insert_beat::game {

// A language file has one text in each line, as "key = text". A line that starts
// with # is a comment.
class Texts {
  public:
    using Log = std::function<void(std::string_view)>;

    // A language with no text.
    Texts() = default;
    // Reads the content of a language file. `log` gets each line that is wrong.
    Texts(std::string_view file, const Log& log);

    // The text of the key, or nothing when the file does not have it.
    [[nodiscard]] std::optional<std::string_view> find(std::string_view key) const;

    // The text of the key with the numbers in the places of its {} marks. A mark
    // with two words, as in "{} {card|cards}", gives the first one when the number
    // before it is 1, and else the second one. A key that the file does not have
    // gives the key itself.
    [[nodiscard]] std::string fill(std::string_view key, std::span<const int> numbers) const;

  private:
    std::map<std::string, std::string, std::less<>> texts_;
};

} // namespace insert_beat::game
