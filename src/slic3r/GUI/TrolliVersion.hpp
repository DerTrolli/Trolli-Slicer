#pragma once

// The version of this fork that the splash screen, the About box and the update check show. Keep it the same as in version.inc.
// It has a header of its own because nearly every file includes common_func.hpp: a new number there compiles all of them again.
#undef TROLLI_VERSION
#define TROLLI_VERSION "0.3.9"
