#include "tests/repo/file_ops/file_calls.h"

#include <algorithm>
#include <cctype>
#include <regex>
#include <set>
#include <sstream>

#include <fnmatch.h>

namespace file_calls {

namespace {

struct Word {
    std::string text;
    int line = 0;
};

bool isLetter(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }

// Where the text that starts in `start` ends. Those that are written R"mark(...)mark" have no escapes.
std::size_t endOfText(std::string_view source, std::size_t start, bool raw) {
    if (raw) {
        const std::size_t open = source.find('(', start);
        if (open == std::string_view::npos)
            return source.size();
        const std::string close = ")" + std::string(source.substr(start + 1, open - start - 1)) + "\"";
        const std::size_t end = source.find(close, open);
        return end == std::string_view::npos ? source.size() : end + close.size();
    }
    std::size_t i = start + 1;
    while (i < source.size() && source[i] != source[start] && source[i] != '\n')
        i += source[i] == '\\' ? 2 : 1;
    return std::min(i + 1, source.size());
}

std::vector<Word> split(std::string_view source) {
    std::vector<Word> words;
    int line = 1;
    std::size_t i = 0;
    const auto advance = [&](std::size_t end) {
        end = std::min(end, source.size());
        line += static_cast<int>(std::count(source.begin() + static_cast<std::ptrdiff_t>(i),
                                            source.begin() + static_cast<std::ptrdiff_t>(end), '\n'));
        i = end;
    };
    while (i < source.size()) {
        const char c = source[i];
        const std::string_view two = source.substr(i, 2);
        std::size_t end = i + 1;
        if (std::isspace(static_cast<unsigned char>(c)) != 0) {
            advance(end);
            continue;
        }
        if (two == "//") {
            advance(source.find('\n', i));
            continue;
        }
        if (two == "/*") {
            const std::size_t close = source.find("*/", i + 2);
            advance(close == std::string_view::npos ? close : close + 2);
            continue;
        }
        if (c == '"' || c == '\'') {
            const bool raw =
                c == '"' && !words.empty() && i > 0 && source[i - 1] == 'R' && words.back().text.back() == 'R';
            words.push_back({"\"", line});
            advance(endOfText(source, i, raw));
            continue;
        }
        if (isLetter(c)) {
            // A number can have quotes between its digits
            const bool number = std::isdigit(static_cast<unsigned char>(c)) != 0;
            while (end < source.size() && (isLetter(source[end]) || (number && source[end] == '\'')))
                ++end;
        } else if (two == "::" || two == "->" || two == "&&") {
            end = i + 2;
        }
        words.push_back({std::string(source.substr(i, end - i)), line});
        advance(end);
    }
    return words;
}

const std::regex& functions() {
    static const std::regex names("rename(at2?)?|_wrename|remove|_wremove|remove_all|_?unlink|_wunlink|unlinkat|"
                                  "_?rmdir|_wrmdir|link(at)?|symlink(at)?|create_(hard_link|symlink|directory_symlink)|"
                                  "f?truncate(64)?|resize_file|_chsize(_s)?|copy_file|"
                                  "DeleteFile[AW]?|RemoveDirectory[AW]?|MoveFile(Ex|WithProgress)?[AW]?|"
                                  "ReplaceFile[AW]?|Create(HardLink|SymbolicLink)[AW]?|CopyFile(Ex)?[AW]?|SetEndOfFile|"
                                  "SetFileInformationByHandle|SHFileOperation[AW]?|SHEmptyRecycleBin[AW]?|"
                                  "move_to_trash|restore_from_trash");
    return names;
}

// Those of platform/util/files.h and trash.h whose name means something else elsewhere
const std::set<std::string>& functionsOfPlatform() {
    static const std::set<std::string> names{"move_without_replacing",
                                             "finish_move",
                                             "hide",
                                             "show",
                                             "finish_showing",
                                             "give_back",
                                             "exchange",
                                             "mend_exchange",
                                             "add_name",
                                             "remove_name",
                                             "remove_name_of",
                                             "remove_empty_folders",
                                             "discard",
                                             "copy_to",
                                             "write_details",
                                             "write_note",
                                             "remove_note",
                                             "recycle",
                                             "move_to_trash",
                                             "restore_from_trash"};
    return names;
}

const std::set<std::string>& functionsOfQt() {
    static const std::set<std::string> names{"remove", "rename", "link", "resize", "rmdir", "rmpath"};
    return names;
}

bool isQtFile(const std::string& word) { return word == "QFile" || word == "QDir"; }

bool isWord(const std::string& word) { return isLetter(word.front()); }

// A name after one of these is a call. After any other, it is being declared: "bool remove(int id);"
bool comesBeforeCall(const std::string& word) {
    static const std::set<std::string> keywords{"return", "else", "do", "case", "throw", "co_return", "co_await"};
    return isWord(word) ? keywords.contains(word) : word != "*" && word != "&" && word != ">" && word != "~";
}

// The word before the parenthesis that closes in `close`
std::string beforeParenthesis(const std::vector<Word>& words, std::size_t close) {
    int depth = 0;
    for (std::size_t i = close + 1; i-- > 0;) {
        depth += words[i].text == ")" ? 1 : words[i].text == "(" ? -1 : 0;
        if (depth == 0)
            return i > 0 ? words[i - 1].text : "";
    }
    return "";
}

} // namespace

std::vector<Call> find(std::string_view source) {
    std::vector<Word> words = split(source);
    // So that there are always two words before
    words.insert(words.begin(), 2, {";", 0});

    std::set<std::string> variables;
    for (std::size_t i = 0; i + 1 < words.size(); ++i) {
        const std::size_t name = words[i + 1].text == "&" || words[i + 1].text == "*" ? i + 2 : i + 1;
        if (isQtFile(words[i].text) && name < words.size() && isWord(words[name].text))
            variables.insert(words[name].text);
    }

    std::vector<Call> calls;
    for (std::size_t i = 2; i + 1 < words.size(); ++i) {
        const std::string& name = words[i].text;
        const std::string& before = words[i - 1].text;
        const std::string& owner = words[i - 2].text;
        if (words[i + 1].text != "(")
            continue;
        bool found = std::regex_match(name, functions());
        if (before == "." || before == "->") {
            const bool is_file =
                variables.contains(owner) || (owner == ")" && isQtFile(beforeParenthesis(words, i - 2)));
            found = name == "moveToTrash" || name == "removeRecursively" || (is_file && functionsOfQt().contains(name));
        } else if (before == "::") {
            const bool global = !isWord(owner) || comesBeforeCall(owner);
            found =
                (found && (global || owner == "std" || owner == "filesystem" || owner == "fs" || isQtFile(owner))) ||
                (owner == "platform" && functionsOfPlatform().contains(name));
        } else {
            found = found && comesBeforeCall(before);
        }
        if (found)
            calls.push_back({name, words[i].line});
    }
    return calls;
}

std::vector<Allowed> readList(const std::string& name, const std::string& text) {
    std::vector<Allowed> list;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        std::istringstream words(line);
        Allowed allowed{name, "", "", 0};
        words >> allowed.path >> allowed.name >> allowed.times;
        list.push_back(allowed);
    }
    return list;
}

std::vector<std::string> problems(const std::map<std::string, std::vector<Call>>& files,
                                  const std::vector<Allowed>& lists) {
    std::vector<std::string> problems;
    std::vector<std::size_t> times(lists.size());
    for (const auto& [path, calls] : files) {
        for (const Call& call : calls) {
            const auto allowed = std::find_if(lists.begin(), lists.end(), [&](const Allowed& each) {
                return each.name == call.name && fnmatch(each.path.c_str(), path.c_str(), 0) == 0;
            });
            const auto index = static_cast<std::size_t>(allowed - lists.begin());
            if (allowed == lists.end() || ++times[index] > allowed->times)
                problems.push_back(path + ":" + std::to_string(call.line) + ": " + call.name +
                                   "() changes files outside core/actions");
        }
    }
    for (std::size_t i = 0; i < lists.size(); ++i) {
        if (times[i] < lists[i].times || lists[i].times == 0)
            problems.push_back(lists[i].list + " expects " + lists[i].name + "() " + std::to_string(lists[i].times) +
                               " times in " + lists[i].path + ", and it is there " + std::to_string(times[i]));
    }
    return problems;
}

} // namespace file_calls
