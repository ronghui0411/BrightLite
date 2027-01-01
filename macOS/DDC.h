#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <unistd.h>

extern CFTypeRef IOAVServiceCreateWithService(CFAllocatorRef, io_service_t);
extern IOReturn IOAVServiceReadI2C(CFTypeRef, uint32_t, uint32_t, void *, uint32_t);
extern IOReturn IOAVServiceWriteI2C(CFTypeRef, uint32_t, uint32_t, void *, uint32_t);

// Only address an unambiguous external display.
static CFTypeRef openMonitor(void) {
    io_iterator_t it;
    if (IOServiceGetMatchingServices(kIOMainPortDefault,
        IOServiceMatching("DCPAVServiceProxy"), &it)) return NULL;
    io_service_t item;
    CFTypeRef handle = NULL;
    int count = 0;
    while ((item = IOIteratorNext(it))) {
        NSString *location = CFBridgingRelease(IORegistryEntryCreateCFProperty(
            item, CFSTR("Location"), NULL, 0));
        if ([location isEqual:@"External"] && ++count == 1)
            handle = IOAVServiceCreateWithService(NULL, item);
        IOObjectRelease(item);
    }
    IOObjectRelease(it);
    if (count == 1) return handle;
    if (handle) CFRelease(handle);
    return NULL;
}

static uint8_t checksum(uint8_t seed, const uint8_t *bytes, size_t length) {
    while (length--) seed ^= *bytes++;
    return seed;
}

static int parseInput(const uint8_t reply[11]) {
    if (reply[0]!=0x6e || reply[1]!=0x88 || reply[2]!=2 || reply[3] ||
        reply[4]!=0x60 || reply[8] || checksum(0x50,reply,11)) return -1;
    return reply[9];
}

static int readInput(CFTypeRef handle) {
    uint8_t request[] = {0x82, 1, 0x60, 0};
    request[3] = checksum(0x6e ^ 0x51, request, 3);
    for (int i=0; i<3; ++i) {
        usleep(40000);
        if (IOAVServiceWriteI2C(handle,0x37,0x51,request,sizeof request)) continue;
        usleep(60000);
        uint8_t reply[11] = {};
        if (IOAVServiceReadI2C(handle,0x37,0,reply,sizeof reply)) continue;
        int value = parseInput(reply);
        if (value>0) return value;
    }
    return -1;
}

static BOOL validPort(int port) { return port >= 15 && port <= 18; }

static BOOL buildPacket(int current, int target, uint8_t bytes[6]) {
    if (!validPort(current) || !validPort(target) || current==target) return NO;
    uint8_t packet[] = {0x84, 3, 0x60, 0, (uint8_t)target, 0};
    packet[5] = checksum(0x6e ^ 0x51, packet, 5);
    memcpy(bytes, packet, 6);
    return YES;
}

static BOOL sendInput(CFTypeRef handle, int current, int target) {
    uint8_t packet[6];
    if (!buildPacket(current,target,packet)) return NO;
    usleep(50000);
    return IOAVServiceWriteI2C(handle,0x37,0x51,packet,sizeof packet)==0;
}
