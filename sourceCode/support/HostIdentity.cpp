#include "HostIdentity.h"
#include <fstream>
#include <stdexcept>
namespace tcu::support {
const std::string& HostBootId() {
    static const std::string value = [] {
        std::ifstream input("/proc/sys/kernel/random/boot_id");
        std::string boot;
        if (!std::getline(input, boot) || boot.size() != 36)
            throw std::runtime_error("Linux boot identity unavailable");
        for (std::size_t i = 0; i < boot.size(); ++i) {
            const auto c = boot[i];
            if (i == 8 || i == 13 || i == 18 || i == 23) {
                if (c != '-')
                    throw std::runtime_error("Invalid Linux boot identity");
            } else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
                throw std::runtime_error("Invalid Linux boot identity");
            }
        }
        return boot;
    }();
    return value;
}
} // namespace tcu::support
