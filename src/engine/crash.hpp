#pragma once

namespace fx {

// On a hard crash, calls `report` with a description that includes the failing
// address before the process ends.
void install_crash_handler(void (*report)(const char*));

}  // namespace fx
