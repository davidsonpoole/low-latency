//
// Created by davidson on 11/9/26.
//

#include "Multiplexor.h"


class Multiplexor {
public:
    void run_loop() {
        while (1) {
            check_events();
            dispatch_events();
        }
    }
};


int main() {



}