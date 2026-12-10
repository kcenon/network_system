#include <kcenon/network/network_system.h>
#include <kcenon/network/version.h>

#include <iostream>

int main() {
    static_assert(KCENON_NETWORK_GENERATION == 2, "Expected generation 2");
    std::cout << "network_system v" << kcenon::network::version_string() << "\n";
    return 0;
}
