#ifndef CORE_REPORT_JSON_WRITER_H
#define CORE_REPORT_JSON_WRITER_H

#include <concepts>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace report {

// Writes one JSON document piece by piece, so that a long list never has to be whole in memory:
//
//   report::JsonWriter json(std::cout);
//   json.beginObject();
//   json.field("files", 2);
//   json.key("names");
//   json.beginArray();
//   json.value("one");
//   json.value("two");
//   json.endArray();
//   json.endObject();
//
// Each field of the document and each element of its lists has its own line, however much there is inside. Whether
// everything has been written is something that the stream knows.
class JsonWriter {
public:
    explicit JsonWriter(std::ostream& out)
        : m_out(out) {}

    void beginObject() { open('{', '}'); }
    void endObject() { close(); }
    void beginArray() { open('[', ']'); }
    void endArray() { close(); }

    // The name of what comes next inside an object
    void key(std::string_view name);

    void value(std::string_view text);
    template <std::integral Number> void value(Number number) {
        if constexpr (std::same_as<Number, bool>)
            write(number ? "true" : "false");
        else
            write(std::to_string(number));
    }

    template <typename Value> void field(std::string_view name, const Value& content) {
        key(name);
        value(content);
    }

    // A path. If it is not UTF-8, another field with the same name and "_base64" has its exact bytes
    void path(std::string_view name, std::string_view bytes);

private:
    struct Level {
        char end;
        bool oneLine;
        bool empty = true;
    };

    void open(char begin, char end);
    void close();
    void separate();
    void write(std::string_view token);

    std::ostream& m_out;
    std::vector<Level> m_levels;
    bool m_afterKey = false;
};

} // namespace report

#endif // CORE_REPORT_JSON_WRITER_H
