#ifndef CORE_INDEX_DATABASE_H
#define CORE_INDEX_DATABASE_H

#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

struct sqlite3;
struct sqlite3_context;
struct sqlite3_stmt;
struct sqlite3_value;

// The part of SQLite that the index uses. Only one thread at a time can use a database and its statements.

// What went wrong, as SQLite and the system say it
struct DatabaseError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

class Statement {
public:
    Statement(sqlite3* connection, const std::string& sql);

    // The parameters are numbered from 1 and keep their value from one run to the next
    void bind(int parameter, int64_t value);
    void bind(int parameter, const std::string& bytes);
    void bindNull(int parameter);
    // For the functions of the program, which get it back with sqlite3_value_pointer() and the same type.
    // It has to live as long as the statement.
    void bindPointer(int parameter, const void* pointer, const char* type);

    // True if there is a row to read. False when it has finished: the next call starts again.
    bool step();
    // Ends a run whose rows are not wanted any more
    void reset();

    // The columns of the row are numbered from 0
    int64_t number(int column) const;
    std::string bytes(int column) const;
    bool isNull(int column) const;

private:
    struct Finalizer {
        void operator()(sqlite3_stmt* statement) const;
    };
    std::unique_ptr<sqlite3_stmt, Finalizer> m_statement;
};

class Database {
public:
    enum class Missing { Create, Fail };

    static Database inMemory();
    Database(const std::filesystem::path& file, Missing missing);

    Statement prepare(const std::string& sql) const;
    // Runs one statement after another. For those that give no rows and have no parameters.
    void execute(const char* sql) const;
    int64_t lastInsertedId() const;

    void copyTo(const Database& other) const;

    // Only the SQL of the program can call it, not the views and triggers that a file can have inside
    using Function = void (*)(sqlite3_context*, int, sqlite3_value**);
    void defineFunction(const char* name, int parameters, Function function) const;

private:
    Database(const char* name, int flags);

    friend class Transaction;
    struct Closer {
        void operator()(sqlite3* connection) const;
    };
    std::unique_ptr<sqlite3, Closer> m_connection;
};

// Everything that is done while it lives is saved by commit(). Without it, nothing is. While it lives, no other program
// can save anything.
class Transaction {
public:
    enum class Use { Read, Write };

    Transaction(const Database& database, Use use);
    ~Transaction();
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    void commit();

private:
    sqlite3* m_connection;
};

#endif // CORE_INDEX_DATABASE_H
