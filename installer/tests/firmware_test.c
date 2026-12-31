#include <assert.h>
#include <string.h>
#include "../src/firmware.h"

int main(void){
    char warning[96];
    assert(!firmware_warning_needed(0,0x03650000u));
    assert(firmware_warning_needed(0,0x03740000u));
    assert(firmware_warning_needed(0,0x03600000u));
    assert(firmware_warning_needed(-1,0x03650000u));
    firmware_message(warning,sizeof warning,0,0x03740000u);
    assert(strstr(warning,"03740000") && strstr(warning,"spoofed"));
    firmware_message(warning,sizeof warning,-1,0);
    assert(strstr(warning,"could not be read"));
    firmware_message(warning,sizeof warning,0,0x03650000u);
    assert(strstr(warning,"3.65") && !strstr(warning,"WARNING"));
    puts("PASS: actual 3.65, spoofed/other firmware, firmware query failure and advisory messages.");
}
