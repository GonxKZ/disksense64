#include "safety.h"

#include <cstdlib>
#include <string>

namespace safety {

bool deletion_allowed() {
    const char* value = std::getenv("DISKSENSE_ALLOW_DELETE");
    if (!value)
        return false;
    std::string answer = value;
    for (char& letter : answer) {
        if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<char>(letter - 'A' + 'a');
    }
    return answer == "1" || answer == "yes" || answer == "true";
}

bool prefer_quarantine() { return !deletion_allowed(); }

} // namespace safety
