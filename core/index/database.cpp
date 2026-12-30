#include "database.h"

#include <sqlite3.h>

#include <system_error>

// Another process only holds the file while it saves a group of files, or while a scan ends and removes what is gone
static constexpr int kMillisecondsToWait = 30 * 1000;

[[noreturn]] static void fail(sqlite3* connection) {
    std::string reason = sqlite3_errmsg(connection);
    // With any other error this number is the one of an older failure
    const int kind = sqlite3_errcode(connection) & 0xFF;
    if (const int code = sqlite3_system_errno(connection); code && (kind == SQLITE_CANTOPEN || kind == SQLITE_IOERR))
        reason += " (" + std::system_category().message(code) + ")";
    throw DatabaseError(reason);
}

static void check(int result, sqlite3* connection) {
    if (result != SQLITE_OK)
        fail(connection);
}

Statement::Statement(sqlite3* connection, const std::string& sql) {
    sqlite3_stmt* statement = nullptr;
    check(sqlite3_prepare_v2(connection, sql.c_str(), -1, &statement, nullptr), connection);
    m_statement.reset(statement);
}

void Statement::Finalizer::operator()(sqlite3_stmt* statement) const { sqlite3_finalize(statement); }

void Statement::bind(int parameter, int64_t value) {
    check(sqlite3_bind_int64(m_statement.get(), parameter, value), sqlite3_db_handle(m_statement.get()));
}

void Statement::bind(int parameter, const std::string& bytes) {
    check(sqlite3_bind_blob64(m_statement.get(), parameter, bytes.data(), bytes.size(), SQLITE_TRANSIENT),
          sqlite3_db_handle(m_statement.get()));
}

void Statement::bindNull(int parameter) {
    check(sqlite3_bind_null(m_statement.get(), parameter), sqlite3_db_handle(m_statement.get()));
}

void Statement::bindPointer(int parameter, const void* pointer, const char* type) {
    check(sqlite3_bind_pointer(m_statement.get(), parameter, const_cast<void*>(pointer), type, nullptr),
          sqlite3_db_handle(m_statement.get()));
}

bool Statement::step() {
    const int result = sqlite3_step(m_statement.get());
    if (result == SQLITE_ROW)
        return true;
    if (result != SQLITE_DONE)
        fail(sqlite3_db_handle(m_statement.get()));
    reset();
    return false;
}

// It gives back the error of the last step(), which has already been thrown
void Statement::reset() { sqlite3_reset(m_statement.get()); }

int64_t Statement::number(int column) const { return sqlite3_column_int64(m_statement.get(), column); }

std::string Statement::bytes(int column) const {
    // In this order: asking for the size first could still change where the bytes are
    const void* start = sqlite3_column_blob(m_statement.get(), column);
    const int size = sqlite3_column_bytes(m_statement.get(), column);
    return start ? std::string(static_cast<const char*>(start), size) : std::string();
}

bool Statement::isNull(int column) const { return sqlite3_column_type(m_statement.get(), column) == SQLITE_NULL; }

Database Database::inMemory() { return Database(":memory:", SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE); }

// SQLite asks for the name in UTF-8 on every system. It opens a file that cannot be written just to read it.
Database::Database(const std::filesystem::path& file, Missing missing)
    : Database(reinterpret_cast<const char*>(file.u8string().c_str()),
               SQLITE_OPEN_READWRITE | (missing == Missing::Create ? SQLITE_OPEN_CREATE : 0)) {}

Database::Database(const char* name, int flags) {
    sqlite3* connection = nullptr;
    // NOMUTEX: the index already lets in one thread at a time, and SQLite would check it again in each call
    const int result = sqlite3_open_v2(name, &connection, flags | SQLITE_OPEN_NOMUTEX, nullptr);
    m_connection.reset(connection); // Also when it fails: it holds the reason
    check(result, connection);
    check(sqlite3_busy_timeout(connection, kMillisecondsToWait), connection);
    execute("PRAGMA foreign_keys = ON;"
            "PRAGMA temp_store = MEMORY;"  // What it sorts does not go to a disk that can be full
            "PRAGMA cache_size = -32768"); // 32 MiB: with the 2 MiB of default, a million files take longer to save
}

void Database::Closer::operator()(sqlite3* connection) const { sqlite3_close_v2(connection); }

Statement Database::prepare(const std::string& sql) const { return Statement(m_connection.get(), sql); }

void Database::execute(const char* sql) const {
    check(sqlite3_exec(m_connection.get(), sql, nullptr, nullptr, nullptr), m_connection.get());
}

int64_t Database::lastInsertedId() const { return sqlite3_last_insert_rowid(m_connection.get()); }

void Database::copyTo(const Database& other) const {
    sqlite3* target = other.m_connection.get();
    sqlite3_backup* copy = sqlite3_backup_init(target, "main", m_connection.get(), "main");
    if (!copy)
        fail(target);
    sqlite3_backup_step(copy, -1);
    check(sqlite3_backup_finish(copy), target);
}

void Database::defineFunction(const char* name, int parameters, Function function) const {
    constexpr int flags = SQLITE_UTF8 | SQLITE_DETERMINISTIC | SQLITE_DIRECTONLY;
    check(sqlite3_create_function_v2(m_connection.get(), name, parameters, flags, nullptr, function, nullptr, nullptr,
                                     nullptr),
          m_connection.get());
}

// IMMEDIATE takes the turn to write from the start. If it asked for it later, two processes that have already read
// would wait for each other and one of them would have to give up.
Transaction::Transaction(const Database& database, Use use)
    : m_connection(database.m_connection.get()) {
    database.execute(use == Use::Write ? "BEGIN IMMEDIATE" : "BEGIN");
}

Transaction::~Transaction() {
    // After some errors, such as a full disk, SQLite has already undone it by itself
    if (!sqlite3_get_autocommit(m_connection))
        sqlite3_exec(m_connection, "ROLLBACK", nullptr, nullptr, nullptr);
}

void Transaction::commit() { check(sqlite3_exec(m_connection, "COMMIT", nullptr, nullptr, nullptr), m_connection); }
