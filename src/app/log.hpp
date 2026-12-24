// The log of the program.
#pragma once

#include <string>

namespace insert_beat::app {

void write_log(const std::string& line);

// Writes the problem with the last error of SDL. Always gives false.
bool fail(const std::string& problem);

} // namespace insert_beat::app
