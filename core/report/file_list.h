#ifndef CORE_REPORT_FILE_LIST_H
#define CORE_REPORT_FILE_LIST_H

#include <optional>
#include <ostream>

#include "core/model/model.h"
#include "json_writer.h"

namespace report {

enum class Format { Json, Csv };

// Writes a list of files one by one, so that it never has to be whole in memory. Both formats are UTF-8:
//
// - JSON: a list with an object per file, {"path": "/a/notes.txt", "size": 5}. JsonWriter::path() says what happens
//   with a path that is not UTF-8.
// - CSV: with the header "path,size,path_base64". It has the quotes of RFC 4180, but its lines end in LF and not in
//   CRLF. The last column is empty except for the paths that the first one cannot show as they are, because they have
//   bytes that are not UTF-8 or control characters other than tabs and line breaks. For those, it has the exact bytes.
class FileList {
public:
    FileList(std::ostream& out, Format format);

    void add(const FileEntry& file);

    // Ends the list. A JSON without its end cannot be read
    void finish();

private:
    std::ostream& m_out;
    std::optional<JsonWriter> m_json;
};

} // namespace report

#endif // CORE_REPORT_FILE_LIST_H
