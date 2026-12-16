#include "machine.hpp"
#include <iostream>
#include <string_view>
int main(int argc,char** argv) try {
    if (argc==2 && std::string_view(argv[1])=="--benchmark") flo::benchmark();
    else flo::selfTest();
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
