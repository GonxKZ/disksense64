#ifndef SERVICES_REQUIRE_FOLDER_H
#define SERVICES_REQUIRE_FOLDER_H

#include <filesystem>

// Throws a std::system_error, with the reason that the system gives, if the folder cannot be opened.
//
// What goes through a folder passes over what it cannot open, so without this the folder itself would look like an
// empty one. It uses the disk: call it from a background task.
void requireFolder(const std::filesystem::path& folder);

#endif // SERVICES_REQUIRE_FOLDER_H
