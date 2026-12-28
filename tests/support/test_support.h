#ifndef TESTS_SUPPORT_TEST_SUPPORT_H
#define TESTS_SUPPORT_TEST_SUPPORT_H

#include <filesystem>
#include <map>
#include <string>

namespace test_support {

// An empty folder inside the test's own temporary folder, removed at the end.
class TemporaryFolder {
public:
    TemporaryFolder();
    ~TemporaryFolder();
    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;

    const std::filesystem::path& path() const { return m_path; }

private:
    std::filesystem::path m_path;
};

// Creates the folders it needs and fails if the file cannot be written.
void writeFile(const std::filesystem::path& path, const std::string& content);
std::string readFile(const std::filesystem::path& path);

// Every file and folder below the root, with the content of the files. Two equal trees prove that nothing changed.
std::map<std::string, std::string> readTree(const std::filesystem::path& root);

void setVariable(const char* name, const std::string& value);
void unsetVariable(const char* name);

} // namespace test_support

#endif // TESTS_SUPPORT_TEST_SUPPORT_H
