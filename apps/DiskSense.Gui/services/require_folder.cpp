#include "services/require_folder.h"

#include <system_error>

void requireFolder(const std::filesystem::path& folder) {
    std::error_code problem;
    const std::filesystem::directory_iterator entries(folder, problem);
    if (problem)
        throw std::system_error(problem);
}
