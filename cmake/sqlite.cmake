# The target "sqlite": the library of the system or, if it is not installed, a fixed version that is downloaded and
# built here. third_party/sqlite/NOTICE.md says where it comes from and how to change it.

# The first version with SQLITE_DIRECTONLY is 3.30, of 2019
find_package(SQLite3 3.30 QUIET GLOBAL)
if(SQLite3_FOUND)
    message(STATUS "SQLite ${SQLite3_VERSION}, from the system")
    if(NOT TARGET SQLite3::SQLite3) # This name is new in CMake 4.3, which warns about the old one
        add_library(SQLite3::SQLite3 ALIAS SQLite::SQLite3)
    endif()
    add_library(sqlite INTERFACE)
    target_link_libraries(sqlite INTERFACE SQLite3::SQLite3)
    return()
endif()

message(STATUS "SQLite 3.55.0, from sqlite.org: it is not installed (libsqlite3-dev in Debian and Ubuntu)")
include(FetchContent)
FetchContent_Declare(sqlite_source
    URL https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip
        https://www2.sqlite.org/2026/sqlite-amalgamation-3550000.zip
        https://www3.sqlite.org/2026/sqlite-amalgamation-3550000.zip
    URL_HASH SHA3_256=d1ae05ff834bde94ce8d795034d3727ea12fae09711b96703539ba580b824214
)
FetchContent_MakeAvailable(sqlite_source)
find_package(Threads REQUIRED)

add_library(sqlite STATIC ${sqlite_source_SOURCE_DIR}/sqlite3.c)
target_include_directories(sqlite SYSTEM PUBLIC ${sqlite_source_SOURCE_DIR})
target_compile_definitions(sqlite PRIVATE
    SQLITE_DQS=0               # A misspelt column between double quotes is an error, not a text
    SQLITE_OMIT_LOAD_EXTENSION # Nothing here loads code from a file
)
# Its warnings are for its authors
target_compile_options(sqlite PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/w,-w>)
target_link_libraries(sqlite PUBLIC Threads::Threads)
