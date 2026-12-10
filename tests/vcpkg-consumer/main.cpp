#include <kcenon/network/network_system.h>
#include <kcenon/network/version.h>

#include <iostream>

int main() {
    static_assert(KCENON_NETWORK_GENERATION == 2, "Expected generation 2");
    std::cout << "network_system v" << KCENON_NETWORK_VERSION_MAJOR << "."
              << KCENON_NETWORK_VERSION_MINOR << "." << KCENON_NETWORK_VERSION_PATCH << "\n";
    return 0;
}
