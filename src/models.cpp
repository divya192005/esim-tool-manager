#include "etm/models.hpp"

namespace etm {

std::string to_string(Status s) {
    switch (s) {
        case Status::OK: return "OK";
        case Status::MISSING: return "MISSING";
        case Status::OUTDATED: return "OUTDATED";
        case Status::UNKNOWN: return "UNKNOWN";
    }
    return "UNKNOWN";
}

std::string OSInfo::describe() const {
    std::string name = system;
    if (!distro_id.empty()) {
        name += " / " + distro_id;
        if (!distro_version.empty()) name += " " + distro_version;
    }
    name += ", " + arch + ", package-manager=" + (package_manager.empty() ? "none" : package_manager);
    if (simulated) name += " [SIMULATED]";
    return name;
}

} // namespace etm
