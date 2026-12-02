#include "fat32_recovery/cli.hpp"

#include <iostream>

#ifdef _WIN32
int wmain(int argc, wchar_t* argv[]) {
#else
int main(int argc, char* argv[]) {
#endif
    return fat32_recovery::run_cli(argc, argv, std::cout, std::cerr);
}
