#pragma once
#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ApplicationServices/ApplicationServices.h>
#include <dlfcn.h>

// The runtime interfaces are optional. Avoid linking to private symbols.
// Use typed messages for struct/scalar arguments and contain ObjC exceptions.
@protocol SYVirtualDescriptor
@property(nonatomic, strong) id queue;
@property(nonatomic, copy) NSString *name;
@property(nonatomic) uint32_t vendorID, productID, serialNum, serialNumber;
@property(nonatomic) uint32_t maxPixelsWide, maxPixelsHigh;
@property(nonatomic) CGSize sizeInMillimeters;
@property(nonatomic) CGPoint redPrimary, greenPrimary, bluePrimary, whitePoint;
@end
@protocol SYVirtualMode
- (instancetype)initWithWidth:(uint32_t)width height:(uint32_t)height refreshRate:(double)rate;
@end
@protocol SYVirtualSettings
@property(nonatomic) uint32_t hiDPI;
@property(nonatomic, copy) NSArray *modes;
@end
@protocol SYVirtualScreen
- (instancetype)initWithDescriptor:(id)descriptor;
- (BOOL)applySettings:(id)settings;
@property(nonatomic, readonly) CGDirectDisplayID displayID;
@end

static inline CGWindowID syAXWindowID(AXUIElementRef element) {
    typedef AXError (*WindowID)(AXUIElementRef, CGWindowID *);
    WindowID readID = (WindowID)dlsym(RTLD_DEFAULT,"_AXUIElementGetWindow");
    CGWindowID result = 0;
    return readID && readID(element, &result) == kAXErrorSuccess ? result : 0;
}

// One owner, released explicitly after restoring the window, even on Esc.
// No display is kept connected between captures.
static inline void *syOpenRetinaScreen(uint32_t w, uint32_t h, CGDirectDisplayID *outID) {
    *outID = 0;
    if (!w || !h || w > 4096 || h > 4096 || (uint64_t)w*h > 11000000) return NULL;
    @autoreleasepool {
        @try {
            Class screen = NSClassFromString(@"CGVirtualDisplay");
            Class modeClass = NSClassFromString(@"CGVirtualDisplayMode");
            id<SYVirtualDescriptor> d = [NSClassFromString(@"CGVirtualDisplayDescriptor") new];
            id<SYVirtualSettings> settings = [NSClassFromString(@"CGVirtualDisplaySettings") new];
            if (!screen || !modeClass || !settings || !d) return NULL;
            d.name = @"ShareY Retina";
            d.queue = dispatch_get_main_queue();
            d.vendorID = 0x5359;
            d.productID = 0x5254;
            d.serialNum = 1;
            d.serialNumber = 1;
            d.maxPixelsWide = 2*w;
            d.maxPixelsHigh = 2*h;
            d.sizeInMillimeters = CGSizeMake(w * 0.25, h * 0.25);
            d.redPrimary = CGPointMake(0.64, 0.33);
            d.greenPrimary = CGPointMake(0.30, 0.60);
            d.bluePrimary = CGPointMake(0.15, 0.06);
            d.whitePoint = CGPointMake(0.3127, 0.3290);
            id mode = [(id<SYVirtualMode>)[modeClass alloc] initWithWidth:w height:h refreshRate:60.0];
            if (!mode) return NULL;
            settings.hiDPI = 1;
            settings.modes = @[mode];
            id<SYVirtualScreen> display = [(id<SYVirtualScreen>)[screen alloc] initWithDescriptor:d];
            if (![display applySettings:settings] || !display.displayID) return NULL;
            *outID = display.displayID;
            return (__bridge_retained void *)display;
        } @catch (NSException *exception) { return NULL; }
    }
}
static inline void syCloseRetinaScreen(void *screen) {
    if (screen) CFRelease(screen);
}
#endif
