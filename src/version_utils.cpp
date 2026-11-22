#include "etm/version_utils.hpp"

#include <regex>
#include <sstream>

#include "etm/models.hpp"

namespace etm {

std::vector<int> parse_version(const std::string& text) {
    // Drop a Debian-style epoch such as "2:" at the start.
    static const std::regex epoch(R"(^\s*\d+:)");
    static const std::regex number(R"(\d+(\.\d+)*)");
    const std::string cleaned = std::regex_replace(text, epoch, "");

    std::smatch match;
    if (!std::regex_search(cleaned, match, number)) {
        throw ToolManagerError("Cannot parse version from '" + text + "'");
    }
    std::vector<int> parts;
    std::stringstream stream(match.str());
    std::string token;
    try {
        while (std::getline(stream, token, '.')) parts.push_back(std::stoi(token));
    } catch (const std::exception&) {
        throw ToolManagerError("Version number too large in '" + text + "'");
    }
    return parts;
}

int compare_versions(const std::string& a, const std::string& b) {
    std::vector<int> va = parse_version(a);
    std::vector<int> vb = parse_version(b);
    const std::size_t size = std::max(va.size(), vb.size());
    va.resize(size, 0);  // pad with zeros so "7" == "7.0"
    vb.resize(size, 0);
    if (va < vb) return -1;
    if (va > vb) return 1;
    return 0;
}

std::optional<std::string> extract_version(const std::string& output, const std::string& regex) {
    static const std::string generic = R"((\d+(?:\.\d+)+))";
    for (const std::string& pattern : {regex, generic}) {
        try {
            std::smatch match;
            if (std::regex_search(output, match, std::regex(pattern)) && match.size() > 1) {
                return match[1].str();
            }
        } catch (const std::regex_error&) {
            // A bad pattern in the config should not crash us; try the next one.
        }
    }
    return std::nullopt;
}

} // namespace etm
