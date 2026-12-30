#ifndef TESTS_REPO_FILE_OPS_FILE_CALLS_H
#define TESTS_REPO_FILE_OPS_FILE_CALLS_H

// Finds in the source code the calls that move, delete, link or cut files.

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace file_calls {

struct Call {
    std::string name;
    int line = 0;
};

// It looks at the words of the code, without comments nor texts, so it does not know the type of a variable: of the
// functions that belong to an object, it only sees those of a QFile or a QDir that is declared in the same file.
std::vector<Call> find(std::string_view source);

// One line of a list: a path that can have asterisks, a function and how many times it is called there
struct Allowed {
    std::string list;
    std::string path;
    std::string name;
    std::size_t times = 0;
};

// Reads "path function times", one for each line
std::vector<Allowed> readList(const std::string& name, const std::string& text);

// Compares what there is in each file, by its path, with the lists. Each problem is a line of text, with the file, the
// line and the function. A list that is longer than necessary is a problem too.
std::vector<std::string> problems(const std::map<std::string, std::vector<Call>>& files,
                                  const std::vector<Allowed>& lists);

} // namespace file_calls

#endif // TESTS_REPO_FILE_OPS_FILE_CALLS_H
