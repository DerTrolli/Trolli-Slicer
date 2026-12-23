#ifndef _common_func_hppp_
#define _common_func_hppp_
#include <iostream>


// Trolli Slicer: own display name and own version (MAJOR.MINOR.PATCH, see CHANGELOG.md).
// The internal keys below stay the Snapmaker Orca ones on purpose: they name the settings folder, the
// profile / 3MF compatibility version and the G-code header, so existing settings and files keep working.
#define SLIC3R_APP_NAME "Trolli Slicer"
#define SLIC3R_APP_KEY "Snapmaker_Orca"
#define TROLLI_VERSION "0.3.0"
#define TROLLI_BASE_NAME "Snapmaker Orca"
#define SLIC3R_VERSION "01.10.01.50"
#define Snapmaker_VERSION "2.4.3"
#define MIN_FIRM_VER "2.0.0"
#ifndef GIT_COMMIT_HASH
#define GIT_COMMIT_HASH "0000000" // 0000000 means uninitialized
#endif
#define SLIC3R_BUILD_ID "2.4.3"
// #define SLIC3R_RC_VERSION "01.10.01.50"
#define BBL_RELEASE_TO_PUBLIC 1
#define BBL_INTERNAL_TESTING 0
#define ORCA_CHECK_GCODE_PLACEHOLDERS 0

namespace common 
{
	std::string get_pc_name();


	std::string get_profile_version();

	std::string getMachineId();

	std::string getLocalArea();

	std::string getLanguage();

    } // namespace common

#endif
