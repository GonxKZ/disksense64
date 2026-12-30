#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <map>
#include <thread>

#include "libs/utils/file_handle.h"
#include "libs/utils/utils.h"
#include "tests/support/test_support.h"

#ifndef _WIN32
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

using test_support::TemporaryFolder;
using test_support::writeFile;

static std::string read(const FileHandle& file, size_t size, uint64_t offset, std::error_code& error) {
    std::string bytes(size, '\0');
    bytes.resize(FileUtils::read_at(file.get(), bytes.data(), size, offset, error));
    return bytes;
}

TEST_CASE("a read says how many bytes there were") {
    TemporaryFolder folder;
    writeFile(folder.path() / "digits", "0123456789");
    const FileHandle file(FileUtils::open_file((folder.path() / "digits").string()));
    REQUIRE(file.isValid());

    std::error_code error;
    CHECK(read(file, 10, 0, error) == "0123456789");
    CHECK(read(file, 100, 0, error) == "0123456789");
    CHECK(read(file, 100, 8, error) == "89");
    CHECK(read(file, 100, 10, error) == "");
    CHECK(read(file, 100, 1000, error) == "");
    CHECK_FALSE(error);
}

TEST_CASE("a read that fails is not the end of the file") {
    char byte = 0;
    std::error_code error;
    CHECK(FileUtils::read_at(INVALID_FILE_HANDLE, &byte, 1, 0, error) == 0);
    CHECK(error);

    TemporaryFolder folder;
    writeFile(folder.path() / "file", "x");
    const FileHandle file(FileUtils::open_file((folder.path() / "file").string()));
    CHECK(read(file, 1, 0, error) == "x");
    CHECK_FALSE(error); // the error of the last time is not kept
}

TEST_CASE("several threads can read the same open file") {
    constexpr size_t BLOCK = 512;
    constexpr size_t BLOCKS = 64;
    std::string content;
    for (size_t i = 0; i < BLOCKS; ++i)
        content.append(BLOCK, static_cast<char>(i));
    TemporaryFolder folder;
    writeFile(folder.path() / "shared", content);
    const FileHandle file(FileUtils::open_file((folder.path() / "shared").string()));

    std::vector<size_t> wrong(4);
    {
        std::vector<std::jthread> threads;
        for (size_t thread = 0; thread < wrong.size(); ++thread) {
            threads.emplace_back([&, thread] {
                for (size_t i = 0; i < 4000; ++i) {
                    const size_t block = (i * 7 + thread * 13) % BLOCKS;
                    std::string bytes(BLOCK, '\0');
                    const bool complete =
                        FileUtils::read_file_data(file.get(), bytes.data(), bytes.size(), block * BLOCK);
                    wrong[thread] += !complete || bytes != content.substr(block * BLOCK, BLOCK);
                }
            });
        }
    }
    CHECK(wrong == std::vector<size_t>(wrong.size()));
}

TEST_CASE("a file opened to write can also be read") {
    TemporaryFolder folder;
    const auto path = folder.path() / "notes.txt";
    writeFile(path, "first");
    const FileHandle file(FileUtils::open_file(path.string(), false));
    REQUIRE(file.isValid());

    std::error_code error;
    CHECK(read(file, 100, 0, error) == "first");
}

TEST_CASE("opening does not create the file that is missing") {
    TemporaryFolder folder;
    const auto path = folder.path() / "typo.txt";

    CHECK_FALSE(FileHandle(FileUtils::open_file(path.string())).isValid());
    CHECK_FALSE(FileHandle(FileUtils::open_file(path.string(), false)).isValid());
    CHECK_FALSE(std::filesystem::exists(path));
}

TEST_CASE("a file for a memory map never replaces another") {
    TemporaryFolder folder;
    const auto path = folder.path() / "map";
    {
        const FileHandle created(FileUtils::create_mapped_file(path.string(), 100));
        CHECK(created.isValid());
    }
    CHECK(std::filesystem::file_size(path) == 100);

    writeFile(path, "somebody's work");
    CHECK_FALSE(FileHandle(FileUtils::create_mapped_file(path.string(), 100)).isValid());
    CHECK(test_support::readFile(path) == "somebody's work");
}

TEST_CASE("the extension is the one of the file, not of its folders") {
    const std::map<std::string, std::string> extensions = {
        {"/home/u.name/file", ""},        {"/x/.bashrc", ""},  {"../README", ""},    {"/a/b.d/", ""},
        {"/x/photo.JPG", ".JPG"},         {"a.tar.gz", ".gz"}, {"test.txt", ".txt"}, {"", ""},
        {"/x/not\xFFutf8.\xFE", ".\xFE"}, {"/x/..", ""},       {".a.txt", ".txt"},   {"/x/a.", "."},
    };
    for (const auto& [path, extension] : extensions) {
        CAPTURE(path);
        CHECK(FileUtils::get_file_extension(path) == extension);
    }
}

TEST_CASE("a folder that cannot be listed is not an empty one") {
    TemporaryFolder folder;
    std::error_code error;
    CHECK(FileUtils::list_directory(folder.path().string(), &error).empty());
    CHECK_FALSE(error);

    CHECK(FileUtils::list_directory((folder.path() / "missing").string(), &error).empty());
    CHECK(error == std::errc::no_such_file_or_directory);
}

#ifdef _WIN32

TEST_CASE("Windows writes the paths with a backslash") {
    CHECK(FileUtils::to_platform_path("C:/Users\\me/file.txt") == "C:\\Users\\me\\file.txt");
}

#else

TEST_CASE("Linux allows a backslash in a name, and it stays") {
    CHECK(FileUtils::to_platform_path("/home/me/a\\b.txt") == "/home/me/a\\b.txt");
}

TEST_CASE("a read of something else than a file fails") {
    std::error_code error;
    const FileHandle folder(::open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    CHECK(read(folder, 100, 0, error) == "");
    CHECK(error == std::errc::is_a_directory);
}

TEST_CASE("a pipe or a folder in place of the file does not stop the program") {
    TemporaryFolder folder;
    const auto pipe = folder.path() / "pipe";
    REQUIRE(mkfifo(pipe.c_str(), 0600) == 0);

    alarm(20); // nobody will write in the pipe, and waiting for it would never end
    CHECK_FALSE(FileHandle(FileUtils::open_file(pipe.string())).isValid());
    CHECK_FALSE(FileHandle(FileUtils::open_file(pipe.string(), false)).isValid());
    CHECK_FALSE(FileHandle(FileUtils::open_file(folder.path().string())).isValid());
    alarm(0);
}

TEST_CASE("the programs that this one starts do not get its open files") {
    TemporaryFolder folder;
    const auto path = folder.path() / "secret";
    writeFile(path, "x");
    const FileHandle existing(FileUtils::open_file(path.string()));
    const FileHandle created(FileUtils::create_mapped_file((folder.path() / "map").string(), 10));

    for (const FileHandle* file : {&existing, &created}) {
        REQUIRE(file->isValid());
        CHECK((fcntl(file->get(), F_GETFD) & FD_CLOEXEC) != 0);
    }
}

TEST_CASE("a link that leads nowhere is listed with its error") {
    TemporaryFolder folder;
    writeFile(folder.path() / "file", "12345");
    std::filesystem::create_symlink("nowhere", folder.path() / "link");

    auto files = FileUtils::list_directory(folder.path().string());
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.name < b.name; });

    REQUIRE(files.size() == 2);
    CHECK(files[0].name == "file");
    CHECK(files[0].size == 5);
    CHECK_FALSE(files[0].error);
    CHECK(files[1].name == "link");
    CHECK(files[1].error == std::errc::no_such_file_or_directory);
}

TEST_CASE("the creation date does not change with the permissions") {
    TemporaryFolder folder;
    const auto path = folder.path() / "file";
    writeFile(path, "x");
    file_info_t before;
    REQUIRE(FileUtils::get_file_info(path.string(), before));

    std::this_thread::sleep_for(std::chrono::milliseconds(1100)); // the dates are in seconds
    std::filesystem::permissions(path, std::filesystem::perms::owner_read);

    file_info_t after;
    REQUIRE(FileUtils::get_file_info(path.string(), after));
    CHECK(after.creation_time == before.creation_time);
}

TEST_CASE("a handle closes its file once") {
    TemporaryFolder folder;
    writeFile(folder.path() / "file", "x");
    const auto open = [&] { return FileUtils::open_file((folder.path() / "file").string()); };
    const auto isOpen = [](file_handle_t file) { return fcntl(file, F_GETFD) != -1; };

    FileHandle first(open());
    const file_handle_t number = first.get();
    FileHandle second(std::move(first));
    CHECK_FALSE(first.isValid()); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move): it is what is tested
    CHECK(second.get() == number);
    CHECK(isOpen(number));

    second = FileHandle(open());
    CHECK_FALSE(isOpen(number));

    const file_handle_t released = second.release();
    CHECK_FALSE(second.isValid());
    CHECK(isOpen(released));
    {
        FileHandle last(released);
        last.close();
        CHECK_FALSE(isOpen(released));
    }
}

#endif
