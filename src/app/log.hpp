// The log of the program.
#pragma once

#include <string>

namespace insert_beat::app {

void write_log(const std::string& line);

// Shows the last line of the log in a message box. A player who starts the game
// from the desktop does not see the log.
void show_last_line();

// Writes the problem with the last error of SDL. Always gives false.
bool fail(const std::string& problem);

} // namespace insert_beat::app
