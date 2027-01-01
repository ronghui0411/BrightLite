#import "DDC.h"
#import <assert.h>
int main(void) {
    uint8_t response[] = {0x6e,0x88,2,0,0x60,0,0,18,0,17,0};
    response[10] = checksum(0x50,response,10);
    assert(parseInput(response)==17);
    response[9] ^= 1;
    assert(parseInput(response)<0);
    response[3] = 1;
    response[10] = checksum(0x50,response,10);
    assert(parseInput(response)<0);
    uint8_t packet[6];
    assert(!buildPacket(-1,18,packet));
    assert(!buildPacket(17,17,packet));
    assert(!buildPacket(17,0,packet));
    for (int target=15; target<=18; target++) {
        assert(buildPacket(target==17?18:17,target,packet));
        uint8_t expected[] = {0x84,3,0x60,0,target,0xd8 ^ target};
        assert(!memcmp(packet,expected,6));
    }
    puts("DDC tests passed");
}
