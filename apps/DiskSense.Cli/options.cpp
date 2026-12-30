#include "options.h"

#include <algorithm>
#include <charconv>
#include <sstream>

#include <CLI11.hpp>

namespace cli {

namespace {

// Writes each option as it is typed, and next to it what it does: "  --min-size=<bytes>     Leave out..."
class HelpFormatter : public CLI::Formatter {
public:
    HelpFormatter() {
        label("POSITIONALS", "Arguments");
        enable_footer_formatting(false); // it would take away the indentation of the examples
    }

    std::string make_usage(const CLI::App* app, std::string) const override { return app->get_usage() + '\n'; }

    std::string make_option(const CLI::Option* option, bool isArgument) const override {
        constexpr size_t width = 30;
        const std::string name = option->get_name(isArgument, true, true);
        const std::string value = option->get_option_text();
        std::string left = isArgument ? "  <" + name + '>' : "  " + name + value;
        const bool fits = left.size() < width;
        left += fits ? std::string(width - left.size(), ' ') : "\n";

        std::ostringstream right;
        CLI::detail::streamOutAsParagraph(right, option->get_description(), 60, std::string(width, ' '), fits);
        return left + right.str() + '\n';
    }
};

} // namespace

static std::string joined(const std::vector<std::string>& words, const std::string& separator) {
    std::string result;
    for (const auto& word : words)
        result += (result.empty() ? "" : separator) + word;
    return result;
}

static std::string withDefault(const std::string& description, const std::string& value) {
    return description + (value.empty() ? "" : " [default: " + value + ']');
}

// "form" is how the option is typed, for the help. The errors say that its "value" is missing
static void setForm(CLI::Option* option, const std::string& form) { option->option_text(form)->type_name("value"); }

Options::Options(const std::string& command, const std::string& description, const std::vector<std::string>& examples)
    : m_app(std::make_unique<CLI::App>(description))
    , m_usage("Usage: " + command) {
    m_app->formatter(std::make_shared<HelpFormatter>());
    m_app->option_defaults()->group("Options");
    m_app->set_help_flag("-h,--help", "Show this help");
    m_app->allow_windows_style_options(false); // "/a" is a folder on every system
    if (!examples.empty())
        m_app->footer("Examples:\n  " + joined(examples, "\n  "));
}

Options::~Options() = default;

void Options::argument(const std::string& name, std::string& value, const std::string& description) {
    m_app->add_option(name, value, description)->required();
    m_usage += " <" + name + '>';
}

void Options::argument(const std::string& name, const std::vector<std::string>& words, std::string& value,
                       const std::string& description) {
    m_app->add_option(name, value, description + ": " + joined(words, " or "))->required()->check(CLI::IsMember(words));
    m_usage += " <" + name + '>';
}

void Options::optionalArgument(const std::string& name, std::string& value, const std::string& description) {
    m_app->add_option(name, value, description);
    m_usage += " [<" + name + ">]";
}

void Options::flag(const std::string& name, bool& value, const std::string& description) {
    const auto alone = [](const std::string& text) {
        return text == "true" ? std::string() : '"' + text + "\" is not expected";
    };
    m_app->add_flag(name, value, description)->check(alone);
}

void Options::yesNo(const std::string& name, bool& value, const std::string& description) {
    CLI::Option* const option = m_app->add_flag(name, value, withDefault(description, value ? "1" : "0"));
    setForm(option->check(CLI::IsMember({"0", "1", "false", "true"})), "=0|1");
}

void Options::number(const std::string& name, const std::string& unit, uint64_t& value, uint64_t low, uint64_t high,
                     const std::string& description) {
    // CLI11 would also take "0x10", and "010" as 8
    const CLI::callback_t read = [name, &value, low, high](const CLI::results_t& given) {
        const std::string& text = given.front();
        uint64_t number = 0;
        const char* const end = text.data() + text.size();
        const auto [stop, error] = std::from_chars(text.data(), end, number);
        if (error != std::errc() || stop != end || number < low || number > high)
            throw CLI::ValidationError(name, '"' + text + "\" is not a whole number between " + std::to_string(low) +
                                                 " and " + std::to_string(high));
        value = number;
        return true;
    };
    setForm(m_app->add_option(name, read, withDefault(description, std::to_string(value))), "=<" + unit + '>');
}

void Options::choice(const std::string& name, const std::vector<std::string>& words, std::string& value,
                     const std::string& description) {
    CLI::Option* const option = m_app->add_option(name, value, withDefault(description, value));
    setForm(option->check(CLI::IsMember(words)), '=' + joined(words, "|"));
}

void Options::text(const std::string& name, const std::string& meaning, std::string& value,
                   const std::string& description) {
    // Without its value, "--extensions --json" would look for the extension "--json"
    const auto isNotAnOption = [](const std::string& given) {
        return given.starts_with("--") ? "there is no value before " + given : std::string();
    };
    CLI::Option* const option = m_app->add_option(name, value, withDefault(description, value));
    setForm(option->check(isNotAnOption), "=<" + meaning + '>');
}

void Options::optionalText(const std::string& name, const std::string& meaning, std::optional<std::string>& value,
                           const std::string& description) {
    // As an option it would take the next argument when it has no value, so it is a flag. "{}" is what a flag without a
    // value gets: here, nothing
    setForm(m_app->add_flag(name + "{}", value, description), "[=<" + meaning + ">]");
}

bool Options::parse(std::vector<std::string> arguments) {
    bool onlyNames = false; // after "--" there are no more options
    for (auto& argument : arguments) {
        const size_t start = !onlyNames && argument.starts_with("--") ? argument.find('=') + 1 : 0;
        if (argument.empty())
            throw Misuse("There is an empty argument");
        if (start == argument.size()) // CLI11 would take the next argument, or give a flag its usual value
            throw Misuse(argument + " has no value");
        onlyNames = onlyNames || argument == "--";

        const std::string value = argument.substr(start);
        if (start > 0 && value == "{}") {
            // CLI11 reads "--json={}" as "--json", and so with every option that can go without a value
            const std::string name = argument.substr(0, start - 1);
            const CLI::Option* const option = m_app->get_option_no_throw(name);
            if (option != nullptr && option->get_items_expected_max() == 0)
                throw Misuse(name + ": \"{}\" is not expected");
        }

        // CLI11 reads "[[aa]]" as an escaped "[a]", which is another folder. Escaped once more, it reads what it says
        if (value.starts_with("[[") && value.ends_with("]]")) {
            argument.resize(start);
            argument += "[[";
            for (const char c : value.substr(1, value.size() - 2))
                argument += {c, c};
            argument += "]]";
        }
    }

    std::reverse(arguments.begin(), arguments.end()); // CLI11 takes them from the end
    try {
        m_app->parse(std::move(arguments));
    } catch (const CLI::CallForHelp&) {
        return false;
    } catch (const CLI::ParseError& error) {
        throw Misuse(error.what());
    }
    return true;
}

std::string Options::help() const {
    m_app->usage(m_usage + " [options]");
    return m_app->help();
}

} // namespace cli
