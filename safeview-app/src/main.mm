#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>
#import <MetalPerformanceShaders/MetalPerformanceShaders.h>
#import <AVFoundation/AVFoundation.h>
#import <IOSurface/IOSurface.h>
#import <QuartzCore/QuartzCore.h>

#include <atomic>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <string>
#include <mutex>
#include <vector>

#if defined(SAFEVIEW_USE_CEF)
#include "include/cef_app.h"
#include "include/cef_application_mac.h"
#include "include/internal/cef_types_color.h"
#include "include/internal/cef_types.h"
#include "include/wrapper/cef_helpers.h"
#include "include/wrapper/cef_library_loader.h"
#endif

#include "safeview/browser_engine.h"
#include "safeview/analysis/frame_downsampler.h"
#include "safeview/analysis/luminance_delta.h"
#include "safeview/pal/interfaces.h"
#include "safeview/sync/av_pipeline.h"

@class AppDelegate;

@interface SafeViewApplication : NSApplication
#if defined(SAFEVIEW_USE_CEF)
<CefAppProtocol>
#endif
{
 @private
  BOOL handlingSendEvent_;
}
@end

@implementation SafeViewApplication
- (BOOL)isHandlingSendEvent {
  return handlingSendEvent_;
}

- (void)setHandlingSendEvent:(BOOL)handlingSendEvent {
  handlingSendEvent_ = handlingSendEvent;
}

- (void)sendEvent:(NSEvent *)event {
#if defined(SAFEVIEW_USE_CEF)
  CefScopedSendingEvent sendingEventScoper;
#endif
  [super sendEvent:event];
}
@end

struct FrameStore {
  std::mutex mutex;
  std::vector<uint8_t> data;
  id<MTLTexture> gpu_texture = nil;
  IOSurfaceRef io_surface = nullptr;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t stride = 0;
  bool has_gpu = false;
  bool has_frame = false;
};

struct BrowserTab {
  std::unique_ptr<safeview::browser_engine::OffscreenBrowser> browser;
  FrameStore frameStore;
  std::string url;
  uint64_t frame_count = 0;
};

static std::string NormalizeURLString(NSString *input) {
  if (!input) {
    return "about:blank";
  }
  NSString *trimmed = [input stringByTrimmingCharactersInSet:
                                   [NSCharacterSet whitespaceAndNewlineCharacterSet]];
  if (trimmed.length == 0) {
    return "about:blank";
  }
  std::string raw([trimmed UTF8String]);
  if (raw.find("://") != std::string::npos ||
      raw.rfind("about:", 0) == 0 ||
      raw.rfind("file:", 0) == 0) {
    return raw;
  }
  const bool has_space = raw.find_first_of(" \t\r\n") != std::string::npos;
  const bool has_dot = raw.find('.') != std::string::npos;
  const bool has_colon = raw.find(':') != std::string::npos;
  const bool looks_like_localhost = raw.rfind("localhost", 0) == 0;
  if (has_space || (!has_dot && !has_colon && !looks_like_localhost)) {
    std::string encoded;
    encoded.reserve(raw.size() * 3);
    for (unsigned char ch : raw) {
      if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
          (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' ||
          ch == '.' || ch == '~') {
        encoded.push_back(static_cast<char>(ch));
      } else if (ch == ' ') {
        encoded.push_back('+');
      } else {
        const char *hex = "0123456789ABCDEF";
        encoded.push_back('%');
        encoded.push_back(hex[(ch >> 4) & 0xF]);
        encoded.push_back(hex[ch & 0xF]);
      }
    }
    return "https://www.google.com/search?q=" + encoded;
  }
  return "https://" + raw;
}

#if !__has_feature(objc_arc)
#define SAFEVIEW_RELEASE(obj) [(obj) release]
#define SAFEVIEW_RETAIN(obj) [(obj) retain]
#else
#define SAFEVIEW_RELEASE(obj)
#define SAFEVIEW_RETAIN(obj)
#endif

static MTLPixelFormat PixelFormatForCef(uint32_t format) {
#if defined(SAFEVIEW_USE_CEF)
  switch (format) {
    case CEF_COLOR_TYPE_RGBA_8888:
      return MTLPixelFormatRGBA8Unorm;
    case CEF_COLOR_TYPE_BGRA_8888:
    default:
      return MTLPixelFormatBGRA8Unorm;
  }
#else
  (void)format;
  return MTLPixelFormatBGRA8Unorm;
#endif
}

static safeview::analysis::PixelFormat AnalysisPixelFormatForCef(uint32_t format) {
#if defined(SAFEVIEW_USE_CEF)
  switch (format) {
    case CEF_COLOR_TYPE_RGBA_8888:
      return safeview::analysis::PixelFormat::kRGBA8;
    case CEF_COLOR_TYPE_BGRA_8888:
    default:
      return safeview::analysis::PixelFormat::kBGRA8;
  }
#else
  (void)format;
  return safeview::analysis::PixelFormat::kBGRA8;
#endif
}

static uint32_t CefModifiersFromEvent(NSEvent *event) {
#if defined(SAFEVIEW_USE_CEF)
  uint32_t modifiers = 0;
  if (!event) {
    return modifiers;
  }
  const NSEventModifierFlags flags = event.modifierFlags;
  if (flags & NSEventModifierFlagShift) {
    modifiers |= EVENTFLAG_SHIFT_DOWN;
  }
  if (flags & NSEventModifierFlagControl) {
    modifiers |= EVENTFLAG_CONTROL_DOWN;
  }
  if (flags & NSEventModifierFlagOption) {
    modifiers |= EVENTFLAG_ALT_DOWN;
  }
  if (flags & NSEventModifierFlagCommand) {
    modifiers |= EVENTFLAG_COMMAND_DOWN;
  }
  if (flags & NSEventModifierFlagCapsLock) {
    modifiers |= EVENTFLAG_CAPS_LOCK_ON;
  }
  const NSUInteger buttons = [NSEvent pressedMouseButtons];
  if (buttons & 1) {
    modifiers |= EVENTFLAG_LEFT_MOUSE_BUTTON;
  }
  if (buttons & 2) {
    modifiers |= EVENTFLAG_RIGHT_MOUSE_BUTTON;
  }
  if (buttons & 4) {
    modifiers |= EVENTFLAG_MIDDLE_MOUSE_BUTTON;
  }
  return modifiers;
#else
  (void)event;
  return 0;
#endif
}

static NSSize BackingSizeForView(NSView *view) {
  if (!view) {
    return NSMakeSize(0, 0);
  }
  NSRect bounds = view.bounds;
  NSRect backing = [view convertRectToBacking:bounds];
  return backing.size;
}

static float DeviceScaleForView(NSView *view) {
  if (!view) {
    return 1.0f;
  }
  NSRect bounds = view.bounds;
  if (bounds.size.width <= 0.0 || bounds.size.height <= 0.0) {
    return 1.0f;
  }
  NSRect backing = [view convertRectToBacking:bounds];
  const CGFloat scale = backing.size.width / bounds.size.width;
  return scale > 0.0 ? static_cast<float>(scale) : 1.0f;
}

static int WindowsKeyCodeFromEvent(NSEvent *event) {
#if defined(SAFEVIEW_USE_CEF)
  if (!event) {
    return 0;
  }
  NSString *chars = event.charactersIgnoringModifiers;
  if (chars.length == 0) {
    return static_cast<int>(event.keyCode);
  }
  const unichar ch = [chars characterAtIndex:0];
  if (ch >= 'a' && ch <= 'z') {
    return static_cast<int>(ch - 'a' + 'A');
  }
  if (ch >= 'A' && ch <= 'Z') {
    return static_cast<int>(ch);
  }
  if (ch >= '0' && ch <= '9') {
    return static_cast<int>(ch);
  }
  switch (ch) {
    case '\r':
      return 13;
    case '\t':
      return 9;
    case ' ':
      return 32;
    case 0x1b:
      return 27;
    case 0x7f:
      return 8;
    default:
      return static_cast<int>(ch);
  }
#else
  (void)event;
  return 0;
#endif
}

@protocol BrowserInputDelegate <NSObject>
- (void)handleMouseDown:(NSEvent *)event;
- (void)handleMouseUp:(NSEvent *)event;
- (void)handleRightMouseDown:(NSEvent *)event;
- (void)handleRightMouseUp:(NSEvent *)event;
- (void)handleOtherMouseDown:(NSEvent *)event;
- (void)handleOtherMouseUp:(NSEvent *)event;
- (void)handleMouseMoved:(NSEvent *)event;
- (void)handleScroll:(NSEvent *)event;
- (void)handleKeyDown:(NSEvent *)event;
- (void)handleKeyUp:(NSEvent *)event;
- (void)handleFlagsChanged:(NSEvent *)event;
@end

@interface BrowserView : MTKView
@property(nonatomic, assign) id<BrowserInputDelegate> inputDelegate;
@end

@implementation BrowserView

- (BOOL)acceptsFirstResponder {
  return YES;
}

- (void)mouseDown:(NSEvent *)event {
  [self.window makeFirstResponder:self];
  if (self.inputDelegate) {
    [self.inputDelegate handleMouseDown:event];
  }
}

- (void)mouseUp:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleMouseUp:event];
  }
}

- (void)rightMouseDown:(NSEvent *)event {
  [self.window makeFirstResponder:self];
  if (self.inputDelegate) {
    [self.inputDelegate handleRightMouseDown:event];
  }
}

- (void)rightMouseUp:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleRightMouseUp:event];
  }
}

- (void)otherMouseDown:(NSEvent *)event {
  [self.window makeFirstResponder:self];
  if (self.inputDelegate) {
    [self.inputDelegate handleOtherMouseDown:event];
  }
}

- (void)otherMouseUp:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleOtherMouseUp:event];
  }
}

- (void)mouseMoved:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleMouseMoved:event];
  }
}

- (void)mouseDragged:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleMouseMoved:event];
  }
}

- (void)rightMouseDragged:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleMouseMoved:event];
  }
}

- (void)otherMouseDragged:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleMouseMoved:event];
  }
}

- (void)scrollWheel:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleScroll:event];
  }
}

- (void)keyDown:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleKeyDown:event];
  }
}

- (void)keyUp:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleKeyUp:event];
  }
}

- (void)flagsChanged:(NSEvent *)event {
  if (self.inputDelegate) {
    [self.inputDelegate handleFlagsChanged:event];
  }
}

@end

@interface Renderer : NSObject <MTKViewDelegate>
- (instancetype)initWithDevice:(id<MTLDevice>)device frameStore:(FrameStore *)frameStore;
- (void)setFrameStore:(FrameStore *)frameStore;
@end

@implementation Renderer {
  id<MTLDevice> _device;
  id<MTLCommandQueue> _queue;
  FrameStore *_frameStore;
  id<MTLTexture> _frameTexture;
}

- (instancetype)initWithDevice:(id<MTLDevice>)device frameStore:(FrameStore *)frameStore {
  if ((self = [super init])) {
    _device = device;
    _queue = [_device newCommandQueue];
    _frameStore = frameStore;
  }
  return self;
}

- (void)setFrameStore:(FrameStore *)frameStore {
  _frameStore = frameStore;
}

- (void)mtkView:(MTKView *)view drawableSizeWillChange:(CGSize)size {
  (void)view;
  (void)size;
}

- (void)drawInMTKView:(MTKView *)view {
  id<CAMetalDrawable> drawable = view.currentDrawable;
  MTLRenderPassDescriptor *descriptor = view.currentRenderPassDescriptor;
  if (!drawable || !descriptor) {
    return;
  }

  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t stride = 0;
  std::vector<uint8_t> localCopy;
  id<MTLTexture> gpuTexture = nil;
  bool hasGpu = false;
  if (_frameStore) {
    std::lock_guard<std::mutex> lock(_frameStore->mutex);
    if (_frameStore->has_gpu && _frameStore->gpu_texture &&
        _frameStore->width > 0 && _frameStore->height > 0) {
      hasGpu = true;
      gpuTexture = _frameStore->gpu_texture;
      width = _frameStore->width;
      height = _frameStore->height;
    } else if (_frameStore->has_frame && _frameStore->width > 0 && _frameStore->height > 0) {
      width = _frameStore->width;
      height = _frameStore->height;
      stride = _frameStore->stride;
      localCopy = _frameStore->data;
    }
  }

  id<MTLCommandBuffer> buffer = [_queue commandBuffer];
  if (hasGpu && gpuTexture) {
    id<MTLBlitCommandEncoder> blit = [buffer blitCommandEncoder];
    [blit copyFromTexture:gpuTexture
              sourceSlice:0
              sourceLevel:0
             sourceOrigin:MTLOriginMake(0, 0, 0)
               sourceSize:MTLSizeMake(width, height, 1)
                toTexture:drawable.texture
         destinationSlice:0
         destinationLevel:0
        destinationOrigin:MTLOriginMake(0, 0, 0)];
    [blit endEncoding];
  } else if (width > 0 && height > 0 && !localCopy.empty()) {
    if (!_frameTexture || _frameTexture.width != width || _frameTexture.height != height) {
      MTLTextureDescriptor *texDesc =
          [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                             width:width
                                                            height:height
                                                         mipmapped:NO];
      texDesc.usage = MTLTextureUsageShaderRead;
      texDesc.storageMode = MTLStorageModeShared;
      texDesc.cpuCacheMode = MTLCPUCacheModeWriteCombined;
      _frameTexture = [_device newTextureWithDescriptor:texDesc];
    }
    MTLRegion region = MTLRegionMake2D(0, 0, width, height);
    [_frameTexture replaceRegion:region
                     mipmapLevel:0
                       withBytes:localCopy.data()
                     bytesPerRow:stride];

    id<MTLBlitCommandEncoder> blit = [buffer blitCommandEncoder];
    [blit copyFromTexture:_frameTexture
              sourceSlice:0
              sourceLevel:0
             sourceOrigin:MTLOriginMake(0, 0, 0)
               sourceSize:MTLSizeMake(width, height, 1)
                toTexture:drawable.texture
         destinationSlice:0
         destinationLevel:0
        destinationOrigin:MTLOriginMake(0, 0, 0)];
    [blit endEncoding];
  } else {
    id<MTLRenderCommandEncoder> encoder = [buffer renderCommandEncoderWithDescriptor:descriptor];
    [encoder endEncoding];
  }
  [buffer presentDrawable:drawable];
  [buffer commit];
}

@end

@interface AppDelegate : NSObject <NSApplicationDelegate, BrowserInputDelegate>
@end

@implementation AppDelegate {
  std::unique_ptr<safeview::pal::WindowPresenter> _windowPresenter;
  std::unique_ptr<safeview::pal::GPUContext> _gpuContext;
  std::unique_ptr<safeview::sync::AVPipeline> _pipeline;
  std::vector<std::unique_ptr<BrowserTab>> _tabs;
  std::vector<std::unique_ptr<BrowserTab>> _closedTabs;
  std::atomic<size_t> _activeTabIndex;
  std::atomic<BrowserTab *> _activeTabPtr;
  id<MTLCommandQueue> _gpuQueue;
  id<MTLDevice> _metalDevice;
  NSWindow *_window;
  NSView *_rootView;
  NSView *_toolbarView;
  NSView *_tabBarView;
  NSStackView *_tabStack;
  NSTextField *_addressField;
  NSButton *_backButton;
  NSButton *_forwardButton;
  NSButton *_reloadButton;
  NSButton *_goButton;
  NSButton *_newTabButton;
  BrowserView *_browserView;
  Renderer *_renderer;
  NSTrackingArea *_trackingArea;
  BOOL _created;
  std::atomic<uint64_t> _frameCount;
  std::atomic<uint64_t> _audioCount;
  std::atomic<uint64_t> _lastFrameTs;
  std::atomic<uint32_t> _lastFrameW;
  std::atomic<uint32_t> _lastFrameH;
  std::atomic<uint64_t> _lastAnalysisNs;
  uint64_t _lastStatsFrames;
  dispatch_queue_t _analysisQueue;
  dispatch_queue_t _audioQueue;
  AVAudioEngine *_audioEngine;
  AVAudioPlayerNode *_audioPlayer;
  AVAudioFormat *_audioFormat;
  bool _analysisEnabled;
  std::mutex _tabsMutex;
  std::mutex _analysisMutex;
  safeview::analysis::DownsampledFrame _prevDownsample;
  bool _hasPrevDownsample;
  std::atomic<float> _lastMeanDelta;
  std::atomic<float> _lastMaxDelta;
  std::atomic<uint32_t> _lastPixelsOver;
  MPSImageLanczosScale *_analysisScaler;
  id<MTLTexture> _analysisTexture;
  std::vector<uint8_t> _analysisBuffer;
  double _lastStatsTime;
}

- (void)ensureAudioEngineForSampleRate:(double)sampleRate channels:(uint32_t)channels {
  if (sampleRate <= 0.0 || channels == 0) {
    return;
  }
  bool needs_reset = false;
  if (!_audioEngine || !_audioPlayer || !_audioFormat) {
    needs_reset = true;
  } else if (fabs(_audioFormat.sampleRate - sampleRate) > 1.0 ||
             _audioFormat.channelCount != channels) {
    needs_reset = true;
  }
  if (!needs_reset) {
    return;
  }
  if (_audioEngine) {
    [_audioEngine stop];
  }
  _audioEngine = [[AVAudioEngine alloc] init];
  _audioPlayer = [[AVAudioPlayerNode alloc] init];
  _audioFormat = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:sampleRate
                                                                channels:channels];
  [_audioEngine attachNode:_audioPlayer];
  [_audioEngine connect:_audioPlayer to:_audioEngine.mainMixerNode format:_audioFormat];
  NSError *error = nil;
  if (![_audioEngine startAndReturnError:&error]) {
    std::fprintf(stderr, "[SafeView][Audio] Failed to start engine: %s\n",
                 error ? error.localizedDescription.UTF8String : "unknown");
  }
  [_audioPlayer play];
}

- (void)createApplication:(id)unused {
  (void)unused;
  if (_created) {
    return;
  }
  _created = YES;
  _frameCount.store(0);
  _audioCount.store(0);
  _lastFrameTs.store(0);
  _lastFrameW.store(0);
  _lastFrameH.store(0);
  _lastAnalysisNs.store(0);
  _lastStatsFrames = 0;
  _activeTabIndex.store(0);
  _activeTabPtr.store(nullptr);
  _hasPrevDownsample = false;
  _lastMeanDelta.store(0.0f);
  _lastMaxDelta.store(0.0f);
  _lastPixelsOver.store(0);
  _lastStatsTime = 0.0;
  _analysisQueue = dispatch_queue_create("safeview.analysis", DISPATCH_QUEUE_SERIAL);
  _audioQueue = dispatch_queue_create("safeview.audio", DISPATCH_QUEUE_SERIAL);
  _audioEngine = nil;
  _audioPlayer = nil;
  _audioFormat = nil;
  const char *analysis_env = std::getenv("SAFEVIEW_ANALYSIS");
  _analysisEnabled = !(analysis_env && analysis_env[0] == '0');

  _windowPresenter = safeview::pal::CreateWindowPresenter(960, 540, "SafeView");
  _gpuContext = safeview::pal::CreateGPUContext();

  _window = (__bridge NSWindow *)_windowPresenter->nativeWindow();
  _metalDevice = (__bridge id<MTLDevice>)_gpuContext->nativeDevice();
  _gpuQueue = [_metalDevice newCommandQueue];
  [self setupUI];
  _windowPresenter->show();

  _pipeline = std::make_unique<safeview::sync::AVPipeline>(8, 8, 100000000ULL);

  [self createTabWithURL:@"https://example.com" makeActive:YES];

  [NSTimer scheduledTimerWithTimeInterval:(1.0 / 60.0)
                                   target:self
                                 selector:@selector(pumpBrowserLoop)
                                 userInfo:nil
                                  repeats:YES];
}

- (void)setupUI {
  NSRect frame = _window.contentView.bounds;
  _rootView = [[NSView alloc] initWithFrame:frame];
  _rootView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

  _toolbarView = [[NSView alloc] initWithFrame:frame];
  _tabBarView = [[NSView alloc] initWithFrame:frame];

  _tabStack = [[NSStackView alloc] initWithFrame:frame];
  _tabStack.orientation = NSUserInterfaceLayoutOrientationHorizontal;
  _tabStack.alignment = NSLayoutAttributeCenterY;
  _tabStack.spacing = 6.0;

  _backButton = [NSButton buttonWithTitle:@"<" target:self action:@selector(onBack:)];
  _forwardButton = [NSButton buttonWithTitle:@">" target:self action:@selector(onForward:)];
  _reloadButton = [NSButton buttonWithTitle:@"Reload" target:self action:@selector(onReload:)];
  _goButton = [NSButton buttonWithTitle:@"Go" target:self action:@selector(onGo:)];
  _newTabButton = [NSButton buttonWithTitle:@"+" target:self action:@selector(onNewTab:)];

  _addressField = [[NSTextField alloc] initWithFrame:frame];
  _addressField.placeholderString = @"Enter URL or search";
  _addressField.target = self;
  _addressField.action = @selector(onGo:);

  [_toolbarView addSubview:_backButton];
  [_toolbarView addSubview:_forwardButton];
  [_toolbarView addSubview:_reloadButton];
  [_toolbarView addSubview:_addressField];
  [_toolbarView addSubview:_goButton];

  [_tabBarView addSubview:_tabStack];
  [_tabBarView addSubview:_newTabButton];

  _browserView = [[BrowserView alloc] initWithFrame:frame device:_metalDevice];
  _browserView.clearColor = MTLClearColorMake(0.08, 0.08, 0.1, 1.0);
  _browserView.framebufferOnly = NO;
  _browserView.preferredFramesPerSecond = 60;
  _browserView.enableSetNeedsDisplay = NO;
  _browserView.paused = NO;
  _browserView.inputDelegate = self;

  _renderer = [[Renderer alloc] initWithDevice:_metalDevice frameStore:nullptr];
  _browserView.delegate = _renderer;

  [_rootView addSubview:_toolbarView];
  [_rootView addSubview:_tabBarView];
  [_rootView addSubview:_browserView];
  _window.contentView = _rootView;
  [_window setAcceptsMouseMovedEvents:YES];
  [[NSNotificationCenter defaultCenter] addObserver:self
                                           selector:@selector(windowDidResize:)
                                               name:NSWindowDidResizeNotification
                                             object:_window];
  [[NSNotificationCenter defaultCenter] addObserver:self
                                           selector:@selector(windowDidBecomeKey:)
                                               name:NSWindowDidBecomeKeyNotification
                                             object:_window];
  [self layoutUI];
  [self ensureTrackingArea];
}

- (void)layoutUI {
  if (!_rootView) {
    return;
  }
  const CGFloat toolbarHeight = 44.0;
  const CGFloat tabBarHeight = 28.0;
  NSRect bounds = _rootView.bounds;
  const CGFloat width = bounds.size.width;
  const CGFloat height = bounds.size.height;

  _toolbarView.frame = NSMakeRect(0, height - toolbarHeight, width, toolbarHeight);
  _tabBarView.frame = NSMakeRect(0, height - toolbarHeight - tabBarHeight, width, tabBarHeight);
  _browserView.frame = NSMakeRect(0, 0, width, height - toolbarHeight - tabBarHeight);

  const CGFloat buttonHeight = 26.0;
  const CGFloat buttonWidth = 28.0;
  const CGFloat pad = 8.0;
  const CGFloat y = (toolbarHeight - buttonHeight) * 0.5;
  CGFloat x = pad;

  _backButton.frame = NSMakeRect(x, y, buttonWidth, buttonHeight);
  x += buttonWidth + 6.0;
  _forwardButton.frame = NSMakeRect(x, y, buttonWidth, buttonHeight);
  x += buttonWidth + 6.0;
  _reloadButton.frame = NSMakeRect(x, y, 60.0, buttonHeight);
  x += 60.0 + 6.0;

  const CGFloat goWidth = 40.0;
  const CGFloat addressWidth = std::max<CGFloat>(200.0, width - x - goWidth - pad * 2.0);
  _addressField.frame = NSMakeRect(x, y, addressWidth, buttonHeight);
  _goButton.frame = NSMakeRect(x + addressWidth + 6.0, y, goWidth, buttonHeight);

  _tabStack.frame = NSMakeRect(pad, 2.0, width - 60.0, tabBarHeight - 4.0);
  _newTabButton.frame = NSMakeRect(width - 36.0, 2.0, 28.0, tabBarHeight - 4.0);

  _browserView.drawableSize = BackingSizeForView(_browserView);
  BrowserTab *active = _activeTabPtr.load(std::memory_order_relaxed);
  if (active && active->browser) {
    NSSize viewSize = _browserView.bounds.size;
    active->browser->resize(static_cast<uint32_t>(viewSize.width),
                            static_cast<uint32_t>(viewSize.height));
    active->browser->setDeviceScaleFactor(DeviceScaleForView(_browserView));
  }
  [self ensureTrackingArea];
}

- (void)windowDidResize:(NSNotification *)notification {
  (void)notification;
  [self layoutUI];
}

- (void)windowDidBecomeKey:(NSNotification *)notification {
  (void)notification;
  BrowserTab *active = _activeTabPtr.load(std::memory_order_relaxed);
  if (active && active->browser) {
    active->browser->setFocus(true);
  }
}

- (void)ensureTrackingArea {
  if (!_browserView) {
    return;
  }
  if (_trackingArea) {
    [_browserView removeTrackingArea:_trackingArea];
    _trackingArea = nil;
  }
  NSTrackingAreaOptions options =
      NSTrackingMouseMoved | NSTrackingActiveAlways | NSTrackingInVisibleRect;
  _trackingArea = [[NSTrackingArea alloc] initWithRect:_browserView.bounds
                                               options:options
                                                 owner:_browserView
                                              userInfo:nil];
  [_browserView addTrackingArea:_trackingArea];
}

- (BrowserTab *)activeTab {
  return _activeTabPtr.load(std::memory_order_relaxed);
}

- (void)createTabWithURL:(NSString *)url makeActive:(BOOL)makeActive {
  safeview::browser_engine::OffscreenConfig offscreen_config{};
  NSSize viewSize = _browserView ? _browserView.bounds.size : NSMakeSize(0, 0);
  if (viewSize.width <= 0 || viewSize.height <= 0) {
    viewSize = NSMakeSize(960, 540);
  }
  offscreen_config.width = static_cast<uint32_t>(viewSize.width);
  offscreen_config.height = static_cast<uint32_t>(viewSize.height);
  offscreen_config.device_scale_factor = DeviceScaleForView(_browserView);
  offscreen_config.windowless_frame_rate = 60;
  const char *gpu_env = std::getenv("SAFEVIEW_CEF_GPU");
  if (gpu_env && gpu_env[0] == '0') {
    offscreen_config.gpu_accel = false;
  }

  auto tab = std::make_unique<BrowserTab>();
  tab->url = NormalizeURLString(url);
  tab->browser = safeview::browser_engine::CreateOffscreenBrowser(offscreen_config);
  BrowserTab *tab_ptr = tab.get();

  if (tab_ptr->browser) {
    tab_ptr->browser->setDeviceScaleFactor(offscreen_config.device_scale_factor);
    __unsafe_unretained AppDelegate *unsafeSelf = self;
    tab_ptr->browser->setFrameCallback([unsafeSelf, tab_ptr](const safeview::browser_engine::FrameDescriptor& frame) {
      if (!unsafeSelf || !tab_ptr) {
        return;
      }
      const bool is_active =
          unsafeSelf->_activeTabPtr.load(std::memory_order_relaxed) == tab_ptr;
      bool copied_gpu = false;
      if (frame.gpu_texture && unsafeSelf->_metalDevice && unsafeSelf->_gpuQueue) {
        IOSurfaceRef surface = (IOSurfaceRef)frame.gpu_texture;
        size_t surface_width = frame.width;
        size_t surface_height = frame.height;
        if (surface) {
          if (surface_width == 0) {
            surface_width = IOSurfaceGetWidth(surface);
          }
          if (surface_height == 0) {
            surface_height = IOSurfaceGetHeight(surface);
          }
        }
        if (surface && surface_width > 0 && surface_height > 0) {
          MTLPixelFormat pixel_format = PixelFormatForCef(frame.gpu_format);
          bool needs_texture = false;
          {
            std::lock_guard<std::mutex> lock(tab_ptr->frameStore.mutex);
            needs_texture = (tab_ptr->frameStore.io_surface != surface ||
                             tab_ptr->frameStore.width != surface_width ||
                             tab_ptr->frameStore.height != surface_height ||
                             !tab_ptr->frameStore.gpu_texture);
          }
          if (needs_texture) {
            MTLTextureDescriptor *source_desc =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:pixel_format
                                                                   width:surface_width
                                                                  height:surface_height
                                                               mipmapped:NO];
            source_desc.usage = MTLTextureUsageShaderRead;
            id<MTLTexture> source =
                [unsafeSelf->_metalDevice newTextureWithDescriptor:source_desc
                                                         iosurface:surface
                                                             plane:0];
            if (source) {
              std::lock_guard<std::mutex> lock(tab_ptr->frameStore.mutex);
              if (tab_ptr->frameStore.gpu_texture) {
                SAFEVIEW_RELEASE(tab_ptr->frameStore.gpu_texture);
                tab_ptr->frameStore.gpu_texture = nil;
              }
              if (tab_ptr->frameStore.io_surface) {
                CFRelease(tab_ptr->frameStore.io_surface);
                tab_ptr->frameStore.io_surface = nullptr;
              }
              tab_ptr->frameStore.io_surface = surface ? (IOSurfaceRef)CFRetain(surface)
                                                       : nullptr;
              tab_ptr->frameStore.gpu_texture = source;
              tab_ptr->frameStore.width = static_cast<uint32_t>(surface_width);
              tab_ptr->frameStore.height = static_cast<uint32_t>(surface_height);
            }
          }
          {
            std::lock_guard<std::mutex> lock(tab_ptr->frameStore.mutex);
            tab_ptr->frameStore.stride = 0;
            tab_ptr->frameStore.has_gpu = true;
            copied_gpu = true;
          }
          id<MTLTexture> analysis_source = nil;
          {
            std::lock_guard<std::mutex> lock(tab_ptr->frameStore.mutex);
            analysis_source = tab_ptr->frameStore.gpu_texture;
          }
          if (unsafeSelf->_analysisEnabled && is_active && !frame.cpu_buffer && analysis_source) {
            const uint64_t now_ns = static_cast<uint64_t>(CACurrentMediaTime() * 1e9);
            const uint64_t last_ns =
                unsafeSelf->_lastAnalysisNs.load(std::memory_order_relaxed);
            if (now_ns < last_ns || (now_ns - last_ns) < 200000000ULL) {
              goto skip_gpu_analysis;
            }
            unsafeSelf->_lastAnalysisNs.store(now_ns, std::memory_order_relaxed);
            const uint32_t width = static_cast<uint32_t>(surface_width);
            const uint32_t height = static_cast<uint32_t>(surface_height);
            if (width > 0 && height > 0 && unsafeSelf->_analysisQueue) {
              id<MTLTexture> retained_source = analysis_source;
              SAFEVIEW_RETAIN(retained_source);
              const uint32_t format = frame.gpu_format;
              AppDelegate *strongSelf = unsafeSelf;
              dispatch_async(unsafeSelf->_analysisQueue, ^{
                if (!strongSelf || !retained_source) {
                  SAFEVIEW_RELEASE(retained_source);
                  return;
                }
                const uint32_t target_width = 64;
                uint32_t target_height = (height * target_width) / width;
                if (target_height == 0) {
                  target_height = 1;
                }
                if (target_height > 64) {
                  target_height = 64;
                }
                if (target_width == 0 || target_height == 0) {
                  SAFEVIEW_RELEASE(retained_source);
                  return;
                }
                {
                  std::lock_guard<std::mutex> lock(strongSelf->_analysisMutex);
                  if (!strongSelf->_analysisTexture ||
                      strongSelf->_analysisTexture.width != target_width ||
                      strongSelf->_analysisTexture.height != target_height) {
                    MTLTextureDescriptor *analysis_desc =
                        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:pixel_format
                                                                           width:target_width
                                                                          height:target_height
                                                                       mipmapped:NO];
                    analysis_desc.storageMode = MTLStorageModeShared;
                    analysis_desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
                    strongSelf->_analysisTexture =
                        [strongSelf->_metalDevice newTextureWithDescriptor:analysis_desc];
                  }
                  if (!strongSelf->_analysisScaler) {
                    strongSelf->_analysisScaler =
                        [[MPSImageLanczosScale alloc] initWithDevice:strongSelf->_metalDevice];
                  }
                }
                if (strongSelf->_analysisTexture) {
                  id<MTLCommandBuffer> analysis_command =
                      [strongSelf->_gpuQueue commandBuffer];
                  if (strongSelf->_analysisScaler) {
                    MPSScaleTransform transform;
                    transform.scaleX = static_cast<double>(target_width) / width;
                    transform.scaleY = static_cast<double>(target_height) / height;
                    transform.translateX = 0.0;
                    transform.translateY = 0.0;
                    strongSelf->_analysisScaler.scaleTransform = &transform;
                    [strongSelf->_analysisScaler encodeToCommandBuffer:analysis_command
                                                         sourceTexture:retained_source
                                                    destinationTexture:strongSelf->_analysisTexture];
                  }
                  [analysis_command commit];
                  [analysis_command waitUntilCompleted];

                  const uint32_t bytes_per_row = target_width * 4;
                  const size_t total_bytes =
                      static_cast<size_t>(bytes_per_row) * target_height;
                  {
                    std::lock_guard<std::mutex> lock(strongSelf->_analysisMutex);
                    strongSelf->_analysisBuffer.resize(total_bytes);
                    MTLRegion region = MTLRegionMake2D(0, 0, target_width, target_height);
                    [strongSelf->_analysisTexture getBytes:strongSelf->_analysisBuffer.data()
                                               bytesPerRow:bytes_per_row
                                                fromRegion:region
                                               mipmapLevel:0];

                    auto downsampled = safeview::analysis::DownsampleLuma(
                        strongSelf->_analysisBuffer.data(),
                        target_width,
                        target_height,
                        bytes_per_row,
                        target_width,
                        target_height,
                        AnalysisPixelFormatForCef(format));
                    if (downsampled.width > 0 && downsampled.height > 0) {
                      if (strongSelf->_hasPrevDownsample &&
                          strongSelf->_prevDownsample.width == downsampled.width &&
                          strongSelf->_prevDownsample.height == downsampled.height) {
                        auto metrics = safeview::analysis::ComputeLuminanceDelta(
                            strongSelf->_prevDownsample, downsampled, 12);
                        strongSelf->_lastMeanDelta.store(metrics.mean_delta,
                                                         std::memory_order_relaxed);
                        strongSelf->_lastMaxDelta.store(metrics.max_delta,
                                                        std::memory_order_relaxed);
                        strongSelf->_lastPixelsOver.store(metrics.pixels_over_threshold,
                                                          std::memory_order_relaxed);
                      }
                      strongSelf->_prevDownsample = std::move(downsampled);
                      strongSelf->_hasPrevDownsample = true;
                    }
                  }
                }
                SAFEVIEW_RELEASE(retained_source);
              });
            }
          }
        skip_gpu_analysis:
          (void)0;
        }
      }
      if (frame.cpu_buffer && frame.cpu_stride > 0 && frame.width > 0 && frame.height > 0) {
        std::lock_guard<std::mutex> lock(tab_ptr->frameStore.mutex);
        const size_t total_bytes =
            static_cast<size_t>(frame.cpu_stride) * static_cast<size_t>(frame.height);
        tab_ptr->frameStore.data.resize(total_bytes);
        std::memcpy(tab_ptr->frameStore.data.data(), frame.cpu_buffer, total_bytes);
        tab_ptr->frameStore.width = frame.width;
        tab_ptr->frameStore.height = frame.height;
        tab_ptr->frameStore.stride = frame.cpu_stride;
        tab_ptr->frameStore.has_frame = true;
        tab_ptr->frameStore.has_gpu = false;
        copied_gpu = false;
      }
      if (!copied_gpu && !frame.cpu_buffer) {
        std::lock_guard<std::mutex> lock(tab_ptr->frameStore.mutex);
        tab_ptr->frameStore.has_gpu = false;
      }
      if (is_active && frame.cpu_buffer && frame.cpu_stride > 0 &&
          frame.width > 0 && frame.height > 0) {
        const uint32_t target_width = 64;
        uint32_t target_height = (frame.height * target_width) / frame.width;
        if (target_height == 0) {
          target_height = 1;
        }
        if (target_height > 64) {
          target_height = 64;
        }
        auto downsampled = safeview::analysis::DownsampleLuma(
            frame.cpu_buffer,
            frame.width,
            frame.height,
            frame.cpu_stride,
            target_width,
            target_height,
            safeview::analysis::PixelFormat::kBGRA8);
        if (downsampled.width > 0 && downsampled.height > 0) {
          std::lock_guard<std::mutex> lock(unsafeSelf->_analysisMutex);
          if (unsafeSelf->_hasPrevDownsample &&
              unsafeSelf->_prevDownsample.width == downsampled.width &&
              unsafeSelf->_prevDownsample.height == downsampled.height) {
            auto metrics = safeview::analysis::ComputeLuminanceDelta(
                unsafeSelf->_prevDownsample, downsampled, 12);
            unsafeSelf->_lastMeanDelta.store(metrics.mean_delta, std::memory_order_relaxed);
            unsafeSelf->_lastMaxDelta.store(metrics.max_delta, std::memory_order_relaxed);
            unsafeSelf->_lastPixelsOver.store(metrics.pixels_over_threshold,
                                              std::memory_order_relaxed);
          }
          unsafeSelf->_prevDownsample = std::move(downsampled);
          unsafeSelf->_hasPrevDownsample = true;
        }
      }
      if (is_active) {
        unsafeSelf->_frameCount.fetch_add(1, std::memory_order_relaxed);
        unsafeSelf->_lastFrameTs.store(frame.timestamp_ns, std::memory_order_relaxed);
        unsafeSelf->_lastFrameW.store(frame.width, std::memory_order_relaxed);
        unsafeSelf->_lastFrameH.store(frame.height, std::memory_order_relaxed);
        if (unsafeSelf->_pipeline) {
          safeview::buffer::VideoFrame video{};
          video.timestamp_ns = frame.timestamp_ns;
          video.width = frame.width;
          video.height = frame.height;
          video.data = nullptr;
          video.stride = 0;
          unsafeSelf->_pipeline->pushVideo(video);
        }
      }
      tab_ptr->frame_count++;
    });

    tab_ptr->browser->setAudioCallback([unsafeSelf, tab_ptr](const safeview::browser_engine::AudioBufferDescriptor& buffer) {
      if (!unsafeSelf || !tab_ptr || !unsafeSelf->_pipeline) {
        return;
      }
      const bool is_active =
          unsafeSelf->_activeTabPtr.load(std::memory_order_relaxed) == tab_ptr;
      if (!is_active) {
        return;
      }
      unsafeSelf->_audioCount.fetch_add(1, std::memory_order_relaxed);
      safeview::buffer::AudioBuffer audio{};
      audio.timestamp_ns = buffer.timestamp_ns;
      audio.sample_rate = buffer.sample_rate;
      audio.channels = buffer.channels;
      if (buffer.interleaved && buffer.frame_count > 0) {
        if (unsafeSelf->_audioQueue) {
          const uint32_t channels = buffer.channels;
          const uint32_t frame_count = buffer.frame_count;
          const uint32_t total_samples = channels * frame_count;
          std::vector<float> samples(buffer.interleaved,
                                     buffer.interleaved + total_samples);
          const double sample_rate = static_cast<double>(buffer.sample_rate);
          dispatch_async(unsafeSelf->_audioQueue, ^{
            [unsafeSelf ensureAudioEngineForSampleRate:sample_rate channels:channels];
            if (!unsafeSelf->_audioPlayer || !unsafeSelf->_audioFormat) {
              return;
            }
            AVAudioPCMBuffer *pcm =
                [[AVAudioPCMBuffer alloc] initWithPCMFormat:unsafeSelf->_audioFormat
                                               frameCapacity:frame_count];
            pcm.frameLength = frame_count;
            if (pcm.floatChannelData) {
              for (uint32_t ch = 0; ch < channels; ++ch) {
                float *dest = pcm.floatChannelData[ch];
                for (uint32_t i = 0; i < frame_count; ++i) {
                  dest[i] = samples[static_cast<size_t>(i) * channels + ch];
                }
              }
              [unsafeSelf->_audioPlayer scheduleBuffer:pcm completionHandler:nil];
            }
          });
        }
        audio.interleaved.assign(buffer.interleaved,
                                 buffer.interleaved + (buffer.frame_count * buffer.channels));
      }
      unsafeSelf->_pipeline->pushAudio(std::move(audio));
    });

    tab_ptr->browser->navigate(tab_ptr->url.c_str());
  }

  size_t new_index = 0;
  {
    std::lock_guard<std::mutex> lock(_tabsMutex);
    _tabs.push_back(std::move(tab));
    new_index = _tabs.size() - 1;
  }
  [self updateTabBar];
  if (makeActive) {
    [self switchToTabIndex:new_index];
  }
}

- (void)switchToTabIndex:(size_t)index {
  BrowserTab *tab_ptr = nullptr;
  {
    std::lock_guard<std::mutex> lock(_tabsMutex);
    if (index >= _tabs.size()) {
      return;
    }
    _activeTabIndex.store(index, std::memory_order_relaxed);
    tab_ptr = _tabs[index].get();
    _activeTabPtr.store(tab_ptr, std::memory_order_relaxed);
  }
  if (tab_ptr && tab_ptr->browser) {
    tab_ptr->browser->setFocus(true);
  }
  if (_renderer && tab_ptr) {
    [_renderer setFrameStore:&tab_ptr->frameStore];
  }
  if (_addressField) {
    _addressField.stringValue = tab_ptr && !tab_ptr->url.empty()
                                    ? [NSString stringWithUTF8String:tab_ptr->url.c_str()]
                                    : @"";
  }
  {
    std::lock_guard<std::mutex> lock(_analysisMutex);
    _prevDownsample = {};
    _hasPrevDownsample = false;
  }
  [self updateTabBar];
  [self layoutUI];
}

- (void)updateTabBar {
  if (!_tabStack) {
    return;
  }
  NSArray<NSView *> *arranged = [_tabStack.arrangedSubviews copy];
  for (NSView *view in arranged) {
    [_tabStack removeArrangedSubview:view];
    [view removeFromSuperview];
  }

  std::lock_guard<std::mutex> lock(_tabsMutex);
  for (size_t i = 0; i < _tabs.size(); ++i) {
    NSString *title = [NSString stringWithFormat:@"Tab %zu", i + 1];
    NSButton *tabButton = [NSButton buttonWithTitle:title
                                             target:self
                                             action:@selector(onTabSelected:)];
    [tabButton setButtonType:NSButtonTypePushOnPushOff];
    tabButton.state = (i == _activeTabIndex.load(std::memory_order_relaxed))
                          ? NSControlStateValueOn
                          : NSControlStateValueOff;
    tabButton.tag = static_cast<NSInteger>(i);
    NSButton *closeButton = [NSButton buttonWithTitle:@"x"
                                               target:self
                                               action:@selector(onTabClose:)];
    closeButton.tag = static_cast<NSInteger>(i);

    NSStackView *tabItem = [[NSStackView alloc] initWithFrame:NSZeroRect];
    tabItem.orientation = NSUserInterfaceLayoutOrientationHorizontal;
    tabItem.alignment = NSLayoutAttributeCenterY;
    tabItem.spacing = 4.0;
    [tabItem addArrangedSubview:tabButton];
    [tabItem addArrangedSubview:closeButton];
    [_tabStack addArrangedSubview:tabItem];
  }
}

- (void)navigateActiveTabToURL:(NSString *)url {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser) {
    return;
  }
  tab->url = NormalizeURLString(url);
  tab->browser->navigate(tab->url.c_str());
  if (_addressField) {
    _addressField.stringValue = [NSString stringWithUTF8String:tab->url.c_str()];
  }
}

- (void)onGo:(id)sender {
  (void)sender;
  [self navigateActiveTabToURL:_addressField.stringValue];
}

- (void)onBack:(id)sender {
  (void)sender;
  BrowserTab *tab = [self activeTab];
  if (tab && tab->browser) {
    tab->browser->goBack();
  }
}

- (void)onForward:(id)sender {
  (void)sender;
  BrowserTab *tab = [self activeTab];
  if (tab && tab->browser) {
    tab->browser->goForward();
  }
}

- (void)onReload:(id)sender {
  (void)sender;
  BrowserTab *tab = [self activeTab];
  if (tab && tab->browser) {
    tab->browser->reload();
  }
}

- (void)onNewTab:(id)sender {
  (void)sender;
  [self createTabWithURL:@"https://example.com" makeActive:YES];
}

- (void)onTabSelected:(id)sender {
  NSButton *button = (NSButton *)sender;
  if (!button) {
    return;
  }
  [self switchToTabIndex:static_cast<size_t>(button.tag)];
}

- (void)onTabClose:(id)sender {
  NSButton *button = (NSButton *)sender;
  if (!button) {
    return;
  }
  size_t index = static_cast<size_t>(button.tag);
  bool should_create = false;
  size_t new_index = 0;
  {
    std::lock_guard<std::mutex> lock(_tabsMutex);
    if (index >= _tabs.size()) {
      return;
    }
    auto closed = std::move(_tabs[index]);
    if (closed && closed->browser) {
      closed->browser->setFrameCallback({});
      closed->browser->setAudioCallback({});
    }
    _closedTabs.push_back(std::move(closed));
    _tabs.erase(_tabs.begin() + static_cast<long>(index));
    if (_tabs.empty()) {
      should_create = true;
    } else {
      new_index = index;
      if (new_index >= _tabs.size()) {
        new_index = _tabs.size() - 1;
      }
    }
  }
  if (should_create) {
    [self createTabWithURL:@"https://example.com" makeActive:YES];
    return;
  }
  [self switchToTabIndex:new_index];
}

- (void)handleMouseDown:(NSEvent *)event {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser || !_browserView) {
    return;
  }
  tab->browser->setFocus(true);
  NSPoint point = [_browserView convertPoint:event.locationInWindow fromView:nil];
  const int x = static_cast<int>(point.x);
  const int y = static_cast<int>(_browserView.bounds.size.height - point.y);
  safeview::browser_engine::MouseEvent mouse{};
  mouse.x = x;
  mouse.y = y;
  mouse.modifiers = CefModifiersFromEvent(event);
  tab->browser->sendMouseDown(mouse, safeview::browser_engine::MouseButton::kLeft, 1);
}

- (void)handleMouseUp:(NSEvent *)event {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser || !_browserView) {
    return;
  }
  NSPoint point = [_browserView convertPoint:event.locationInWindow fromView:nil];
  const int x = static_cast<int>(point.x);
  const int y = static_cast<int>(_browserView.bounds.size.height - point.y);
  safeview::browser_engine::MouseEvent mouse{};
  mouse.x = x;
  mouse.y = y;
  mouse.modifiers = CefModifiersFromEvent(event);
  tab->browser->sendMouseUp(mouse, safeview::browser_engine::MouseButton::kLeft, 1);
}

- (void)handleRightMouseDown:(NSEvent *)event {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser || !_browserView) {
    return;
  }
  tab->browser->setFocus(true);
  NSPoint point = [_browserView convertPoint:event.locationInWindow fromView:nil];
  const int x = static_cast<int>(point.x);
  const int y = static_cast<int>(_browserView.bounds.size.height - point.y);
  safeview::browser_engine::MouseEvent mouse{};
  mouse.x = x;
  mouse.y = y;
  mouse.modifiers = CefModifiersFromEvent(event);
  tab->browser->sendMouseDown(mouse, safeview::browser_engine::MouseButton::kRight, 1);
}

- (void)handleRightMouseUp:(NSEvent *)event {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser || !_browserView) {
    return;
  }
  NSPoint point = [_browserView convertPoint:event.locationInWindow fromView:nil];
  const int x = static_cast<int>(point.x);
  const int y = static_cast<int>(_browserView.bounds.size.height - point.y);
  safeview::browser_engine::MouseEvent mouse{};
  mouse.x = x;
  mouse.y = y;
  mouse.modifiers = CefModifiersFromEvent(event);
  tab->browser->sendMouseUp(mouse, safeview::browser_engine::MouseButton::kRight, 1);
}

- (void)handleOtherMouseDown:(NSEvent *)event {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser || !_browserView) {
    return;
  }
  tab->browser->setFocus(true);
  NSPoint point = [_browserView convertPoint:event.locationInWindow fromView:nil];
  const int x = static_cast<int>(point.x);
  const int y = static_cast<int>(_browserView.bounds.size.height - point.y);
  safeview::browser_engine::MouseEvent mouse{};
  mouse.x = x;
  mouse.y = y;
  mouse.modifiers = CefModifiersFromEvent(event);
  tab->browser->sendMouseDown(mouse, safeview::browser_engine::MouseButton::kMiddle, 1);
}

- (void)handleOtherMouseUp:(NSEvent *)event {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser || !_browserView) {
    return;
  }
  NSPoint point = [_browserView convertPoint:event.locationInWindow fromView:nil];
  const int x = static_cast<int>(point.x);
  const int y = static_cast<int>(_browserView.bounds.size.height - point.y);
  safeview::browser_engine::MouseEvent mouse{};
  mouse.x = x;
  mouse.y = y;
  mouse.modifiers = CefModifiersFromEvent(event);
  tab->browser->sendMouseUp(mouse, safeview::browser_engine::MouseButton::kMiddle, 1);
}

- (void)handleMouseMoved:(NSEvent *)event {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser || !_browserView) {
    return;
  }
  NSPoint point = [_browserView convertPoint:event.locationInWindow fromView:nil];
  const int x = static_cast<int>(point.x);
  const int y = static_cast<int>(_browserView.bounds.size.height - point.y);
  safeview::browser_engine::MouseEvent mouse{};
  mouse.x = x;
  mouse.y = y;
  mouse.modifiers = CefModifiersFromEvent(event);
  tab->browser->sendMouseMove(mouse, false);
}

- (void)handleScroll:(NSEvent *)event {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser || !_browserView) {
    return;
  }
  NSPoint point = [_browserView convertPoint:event.locationInWindow fromView:nil];
  const int x = static_cast<int>(point.x);
  const int y = static_cast<int>(_browserView.bounds.size.height - point.y);
  safeview::browser_engine::MouseEvent mouse{};
  mouse.x = x;
  mouse.y = y;
  mouse.modifiers = CefModifiersFromEvent(event);
  const int delta_x = static_cast<int>(event.scrollingDeltaX);
  const int delta_y = static_cast<int>(event.scrollingDeltaY);
  tab->browser->sendMouseWheel(mouse, delta_x, delta_y);
}

- (void)handleKeyDown:(NSEvent *)event {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser) {
    return;
  }
  safeview::browser_engine::KeyEvent key{};
  key.type = safeview::browser_engine::KeyEventType::kKeyDown;
  key.native_key_code = static_cast<int>(event.keyCode);
  key.key_code = WindowsKeyCodeFromEvent(event);
  key.modifiers = CefModifiersFromEvent(event);
  tab->browser->sendKeyEvent(key);

  NSString *chars = event.characters;
  if (chars.length > 0) {
    for (NSUInteger i = 0; i < chars.length; ++i) {
      unichar ch = [chars characterAtIndex:i];
      safeview::browser_engine::KeyEvent char_event{};
      char_event.type = safeview::browser_engine::KeyEventType::kChar;
      char_event.native_key_code = static_cast<int>(event.keyCode);
      char_event.key_code = static_cast<int>(ch);
      char_event.character = static_cast<uint16_t>(ch);
      char_event.modifiers = CefModifiersFromEvent(event);
      tab->browser->sendKeyEvent(char_event);
    }
  }
}

- (void)handleKeyUp:(NSEvent *)event {
  BrowserTab *tab = [self activeTab];
  if (!tab || !tab->browser) {
    return;
  }
  safeview::browser_engine::KeyEvent key{};
  key.type = safeview::browser_engine::KeyEventType::kKeyUp;
  key.native_key_code = static_cast<int>(event.keyCode);
  key.key_code = WindowsKeyCodeFromEvent(event);
  key.modifiers = CefModifiersFromEvent(event);
  tab->browser->sendKeyEvent(key);
}

- (void)handleFlagsChanged:(NSEvent *)event {
  (void)event;
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
  (void)notification;
  [self createApplication:nil];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
  (void)sender;
  return YES;
}

- (void)pumpBrowserLoop {
  safeview::browser_engine::DoMessageLoopWork();
  {
    std::lock_guard<std::mutex> lock(_tabsMutex);
    for (const auto& tab : _tabs) {
      if (tab && tab->browser) {
        tab->browser->tick();
      }
    }
  }
  if (_pipeline) {
    safeview::buffer::VideoFrame video{};
    safeview::buffer::AudioBuffer audio{};
    _pipeline->popReady(static_cast<uint64_t>(CACurrentMediaTime() * 1e9), &video, &audio);
  }
  const double now = CACurrentMediaTime();
  if (now - _lastStatsTime >= 1.0) {
    _lastStatsTime = now;
    const uint64_t frames = _frameCount.load(std::memory_order_relaxed);
    const uint64_t fps = frames >= _lastStatsFrames ? (frames - _lastStatsFrames) : 0;
    _lastStatsFrames = frames;
    const uint64_t audios = _audioCount.load(std::memory_order_relaxed);
    const uint64_t ts = _lastFrameTs.load(std::memory_order_relaxed);
    const uint32_t w = _lastFrameW.load(std::memory_order_relaxed);
    const uint32_t h = _lastFrameH.load(std::memory_order_relaxed);
    const float mean_delta = _lastMeanDelta.load(std::memory_order_relaxed);
    const float max_delta = _lastMaxDelta.load(std::memory_order_relaxed);
    const uint32_t pixels_over = _lastPixelsOver.load(std::memory_order_relaxed);
    NSString *url = @"";
    BrowserTab *active = _activeTabPtr.load(std::memory_order_relaxed);
    if (active && !active->url.empty()) {
      url = [NSString stringWithUTF8String:active->url.c_str()];
    }
    NSString *title =
        [NSString stringWithFormat:@"SafeView — %@ fps:%llu frames:%llu audio:%llu %ux%u ts:%llu Δmean:%.1f Δmax:%.1f over:%u",
                                   url,
                                   fps,
                                   frames,
                                   audios,
                                   w,
                                   h,
                                   ts,
                                   mean_delta,
                                   max_delta,
                                   pixels_over];
    _window.title = title;
  }
}

- (void)applicationWillTerminate:(NSNotification *)notification {
  (void)notification;
#if defined(SAFEVIEW_USE_CEF)
  CefQuitMessageLoop();
#endif
}

@end

int main(int argc, const char *argv[]) {
#if defined(SAFEVIEW_USE_CEF)
  CefScopedLibraryLoader library_loader;
  if (!library_loader.LoadInMain()) {
    return 1;
  }
#endif

  @autoreleasepool {
    [SafeViewApplication sharedApplication];
    if (![NSApp isKindOfClass:[SafeViewApplication class]]) {
      return 1;
    }

    safeview::browser_engine::RuntimeConfig runtime_config{};
#if defined(SAFEVIEW_USE_CEF)
    runtime_config.external_message_pump = false;
#else
    runtime_config.external_message_pump = true;
#endif
    if (!safeview::browser_engine::InitializeRuntimeWithArgs(
            runtime_config, argc, const_cast<char **>(argv))) {
      return 1;
    }

    NSApplication *app = NSApp;
    AppDelegate *delegate = [[AppDelegate alloc] init];
    app.delegate = delegate;
    [delegate performSelectorOnMainThread:@selector(createApplication:)
                               withObject:nil
                            waitUntilDone:NO];
#if defined(SAFEVIEW_USE_CEF)
    CefRunMessageLoop();
#else
    [NSApp run];
#endif
    safeview::browser_engine::ShutdownRuntime();
  }
  return 0;
}
