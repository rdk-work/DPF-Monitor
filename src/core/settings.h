// Set default thresholds and validate user settings.
#pragma once
#include <stdint.h>
namespace dpf {
struct Settings {
    int nearG10=180, fullG10=215, high=450, low=400, brightness=85, audio=1;
    bool valid() const {
        return nearG10>=50 && nearG10<fullG10 && fullG10<=500 &&
               low>=200 && high>low && high<=800 && brightness>=10 &&
               brightness<=100 && (audio==0 || audio==1);
    }
};
}
