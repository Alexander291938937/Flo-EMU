#include "gamepad.hpp"
#include <iostream>

int main() {
    flo::PadBindings bindings{{{true,0,25,0,1},{true,1,40,4,31}}};
    flo::PadInputs inputs{};
    inputs[0]={true,8192,-8193,0,0,1}; // Exact dead-zone X is neutral, down and fire.
    inputs[1]={true,-14000,0,0,1,std::uint32_t{1}<<31}; // Up, left and second on port 2.
    int dirs=255^4, buttons=255^4; // Existing port-1 keyboard left and secondary button.
    flo::mergePads(bindings,inputs,dirs,buttons);
    if (dirs!=(255^86) || buttons!=(255^76)) {
        std::cerr<<"Both ports must combine keyboard, axes, D-pad and custom buttons\n";
        return 1;
    }
    inputs[1].connected=false;
    dirs=255^4; buttons=255^4;
    flo::mergePads(bindings,inputs,dirs,buttons);
    if (dirs!=(255^6) || buttons!=(255^68)) {
        std::cerr<<"Disconnect must release only disconnected pad's inputs\n";
        return 2;
    }
    // Empty/disconnected pads, disabled bindings and out-of-range button or
    // device indices cannot clear keyboard lines or cause an illegal shift.
    bindings={{{false,0,25,0,1},{true,42,25,-1,42}}};
    const int oldDirs=dirs,oldButtons=buttons;
    flo::mergePads(bindings,inputs,dirs,buttons);
    if (dirs!=oldDirs || buttons!=oldButtons || flo::padButton(1,32) || flo::padButton(1,-1)) return 3;
}
