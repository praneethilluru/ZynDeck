#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, ZynDeckSignalState) {
  ZynDeckSignalStateConnecting = 0,
  ZynDeckSignalStateConnected,
  ZynDeckSignalStateFailed,
  ZynDeckSignalStateClosed,
  ZynDeckSignalStateReconnecting,
  ZynDeckSignalStateServerClosed,
  ZynDeckSignalStateTLSCertificateError,
  ZynDeckSignalStateCredentialUnavailable,
  ZynDeckSignalStateServerRestarting,
};

typedef NS_ENUM(NSInteger, ZynDeckConnectionState) {
  ZynDeckConnectionStateConnecting = 0,
  ZynDeckConnectionStateConnected,
  ZynDeckConnectionStateGathering,
  ZynDeckConnectionStateDisconnected,
  ZynDeckConnectionStateFailed,
  ZynDeckConnectionStateClosed,
  ZynDeckConnectionStateIncorrectPassword,
  ZynDeckConnectionStateNoSuchID,
  ZynDeckConnectionStateRemoteUnavailable,
  ZynDeckConnectionStateProxyRelayUnavailable,
};

typedef NS_ENUM(NSInteger, ZynDeckPointerAction) {
  ZynDeckPointerActionMove = 0,
  ZynDeckPointerActionLeftDown,
  ZynDeckPointerActionLeftUp,
  ZynDeckPointerActionRightDown,
  ZynDeckPointerActionRightUp,
  ZynDeckPointerActionMiddleDown,
  ZynDeckPointerActionMiddleUp,
};

typedef NS_ENUM(NSInteger, ZynDeckVideoAdaptationPolicy) {
  ZynDeckVideoAdaptationPolicyFrameRatePriority = 0,
  ZynDeckVideoAdaptationPolicyQualityPriority,
  ZynDeckVideoAdaptationPolicyBalanced,
};

@class ZynDeckRTCBridge;
@class UIImage;

typedef NS_ENUM(NSInteger, ZynDeckTraversalMode) {
  ZynDeckTraversalModeUnknown = 0,
  ZynDeckTraversalModeDirect,
  ZynDeckTraversalModeRelay,
};

typedef struct {
  uint32_t inboundBitrate;
  uint32_t outboundBitrate;
  float lossRate;
} ZynDeckTrafficStats;

/// Value snapshot: no MiniRTC callback-owned memory crosses the main queue.
typedef struct {
  ZynDeckTrafficStats video;
  ZynDeckTrafficStats audio;
  ZynDeckTrafficStats data;
  ZynDeckTrafficStats total;
  double rttMilliseconds;
  BOOL srtpActive;
  ZynDeckTraversalMode traversalMode;
  char relayProtocol[8];
} ZynDeckNetworkStats;

@protocol ZynDeckRTCBridgeDelegate <NSObject>
@optional
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didChangeSignalState:(ZynDeckSignalState)state;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didChangeIdentityStorageError:(BOOL)hasError;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    joinDelivery:(NSString *)status remoteID:(NSString *)remoteID;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didChangeConnectionState:(ZynDeckConnectionState)state
                    remoteID:(NSString *)remoteID
                      detail:(NSString *)detail
    NS_SWIFT_NAME(rtcBridge(_:didChange:remoteID:detail:));
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didProvisionIdentity:(NSString *)identity;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didReceivePixelBuffer:(CVPixelBufferRef)pixelBuffer
                    width:(NSInteger)width
                   height:(NSInteger)height
            captureUptime:(NSTimeInterval)captureUptime;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didReceiveHostName:(NSString *)hostName
            appVersion:(NSString *)appVersion
              platform:(NSString *)platform
          displayNames:(NSArray<NSString *> *)displayNames
          displaySizes:(NSArray<NSValue *> *)displaySizes
 supportsVideoSettings:(BOOL)supportsVideoSettings
 supportsHighFrameRate:(BOOL)supportsHighFrameRate
     supportsTextInput:(BOOL)supportsTextInput
 supportsRelativeMouse:(BOOL)supportsRelativeMouse
   supportsNativeTouch:(BOOL)supportsNativeTouch
     supportsNativePen:(BOOL)supportsNativePen
    supportsMicrophone:(BOOL)supportsMicrophone
      lockOnDisconnect:(nullable NSNumber *)lockOnDisconnect
 otherControllersConnected:(BOOL)otherControllersConnected;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge disconnectLockResult:(uint32_t)requestID accepted:(BOOL)accepted;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge microphoneRequest:(uint32_t)request
          sharing:(BOOL)sharing error:(NSString *)error;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didReceiveVideoSettingsQuality:(NSInteger)quality
                        frameRate:(NSInteger)frameRate
                       preference:(NSInteger)preference
                        requestID:(uint32_t)requestID
                         accepted:(BOOL)accepted;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didReceivePresence:(NSDictionary<NSString *, NSNumber *> *)presence
               snapshot:(BOOL)snapshot;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didReceiveDisplayResolutions:(NSData *)message;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didFailDisplayResolutionRequest:(uint32_t)requestID;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didReceiveAnnouncementMessage:(NSData *)message;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didFailAnnouncementRequest:(NSString *)requestID;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
      didReceiveCursorShape:(NSInteger)shape
                     bitmap:(nullable UIImage *)bitmap
                    hotspot:(CGPoint)hotspot
             positionUpdate:(BOOL)positionUpdate
              positionValid:(BOOL)positionValid
                          x:(float)x
                          y:(float)y
              visualOffsetX:(float)visualOffsetX
              visualOffsetY:(float)visualOffsetY
               displayIndex:(NSInteger)displayIndex;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didReceiveClipboardText:(NSString *)text;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didReceiveServiceAvailable:(BOOL)available
              interactiveStage:(NSString *)stage;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didSendSecureAttention:(BOOL)success;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didReceivePrivacyStatus:(NSData *)data;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didSendPrivacyRequest:(uint32_t)requestID success:(BOOL)success;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didUpdateFileTransfer:(NSString *)fileName
                 progress:(double)progress
                  sending:(BOOL)sending;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didReceiveFileAtURL:(NSURL *)fileURL;
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didUpdateNetworkStats:(ZynDeckNetworkStats)stats
             localDecoder:(NSString *)decoder
            localEndpoint:(NSString *)localEndpoint
           remoteEndpoint:(NSString *)remoteEndpoint
    NS_SWIFT_NAME(rtcBridge(_:didUpdateNetworkStats:localDecoder:localEndpoint:remoteEndpoint:));
- (void)rtcBridge:(ZynDeckRTCBridge *)bridge
    didUpdateRemoteVideoEncoder:(NSString *)encoder captureMethod:(NSString *)captureMethod;
@end

/// Objective-C++ boundary around the native MiniRTC C API.
///
/// All MiniRTC ownership and calls are serialized internally. Delegate methods
/// are delivered on the main queue so SwiftUI never touches callback threads.
@interface ZynDeckRTCBridge : NSObject
- (instancetype)init NS_UNAVAILABLE;
/// Delivers owned PCM on the player's serial queue, independently of UI delegates.
- (instancetype)initWithAudioQueue:(dispatch_queue_t)queue
                      audioHandler:(void (^)(NSData *pcm, NSTimeInterval receivedAt))handler;
@property(nonatomic) BOOL viewOnly;
+ (NSString *)gameLayout:(NSString *)request NS_SWIFT_NAME(gameLayout(_:));
+ (NSString *)diagnosticReport:(NSString *)host port:(NSInteger)port lastFailure:(BOOL)failure
    NS_SWIFT_NAME(diagnosticReport(_:port:lastFailure:));
+ (NSString *)historyEndpoint:(NSString *)host port:(NSInteger)port NS_SWIFT_NAME(historyEndpoint(_:port:));
+ (BOOL)isDomainEndpoint:(NSString *)input NS_SWIFT_NAME(isDomainEndpoint(_:));
+ (nullable NSString *)normalizedProxy:(NSString *)input full:(BOOL)full NS_SWIFT_NAME(normalizedProxy(_:full:));
+ (nullable NSString *)directEndpoint:(NSString *)input NS_SWIFT_NAME(directEndpoint(_:));
+ (nullable NSDictionary<NSString *, NSString *> *)deviceTrustInfoForDeviceID:(NSString *)deviceID;

@property(nonatomic, weak, nullable) id<ZynDeckRTCBridgeDelegate> delegate;

// Uses the same release/patch ordering as the desktop controller.
+ (nullable NSString *)availableUpdateForAppVersion:(NSString *)appVersion
                                       releaseJSON:(NSData *)releaseJSON
    NS_SWIFT_NAME(availableUpdate(appVersion:releaseJSON:));

- (void)configureWithSignalHost:(NSString *)host
                     signalPort:(NSInteger)signalPort
                          proxy:(NSString *)proxy full:(BOOL)full;
- (void)setVideoAdaptationPolicy:(ZynDeckVideoAdaptationPolicy)policy;
- (void)sendVideoSettingsWithQuality:(NSInteger)quality
                          frameRate:(NSInteger)frameRate
                         preference:(NSInteger)preference
                          requestID:(uint32_t)requestID
    NS_SWIFT_NAME(sendVideoSettings(quality:frameRate:preference:requestID:));
- (void)requestDisconnectLock:(uint32_t)requestID;
- (void)sendDisplayResolution:(NSInteger)displayID
                  displayKey:(NSString *)displayKey
                       width:(NSInteger)width
                      height:(NSInteger)height
                   requestID:(uint32_t)requestID
    NS_SWIFT_NAME(sendDisplayResolution(displayID:displayKey:width:height:requestID:));
- (void)requestPresenceForRemoteIDs:(NSArray<NSString *> *)remoteIDs
                         subscribe:(BOOL)subscribe
    NS_SWIFT_NAME(requestPresence(remoteIDs:subscribe:));
- (void)invalidatePresence;
- (void)sendAnnouncementRequest:(NSData *)request requestID:(NSString *)requestID
    NS_SWIFT_NAME(sendAnnouncementRequest(_:requestID:));

- (void)connectToRemoteID:(NSString *)remoteID
                 password:(NSString *)password
              expectedKey:(NSString *)expectedKey
                    saved:(BOOL)saved
               forceRelay:(BOOL)forceRelay
       displayResolutions:(NSData *)displayResolutions;
- (void)disconnect;
- (void)verifySignalingAfterBackground:(BOOL)afterBackground
    NS_SWIFT_NAME(verifySignaling(afterBackground:));
// Close both session and signaling peers, including automatic reconnection.
- (void)stopNetworking;
- (void)requestKeyFrame;

- (void)gameControl:(NSInteger)control x:(float)x y:(float)y binding:(NSInteger)binding
           pointerX:(float)pointerX pointerY:(float)pointerY
    NS_SWIFT_NAME(gameControl(_:x:y:binding:pointerX:pointerY:));
- (void)sendTouchContacts:(NSArray<NSArray<NSNumber *> *> *)contacts display:(NSInteger)display
    NS_SWIFT_NAME(sendTouch(contacts:display:));
- (void)sendPointerAtX:(float)x
                     y:(float)y
                action:(ZynDeckPointerAction)action
    NS_SWIFT_NAME(sendPointer(x:y:action:));
- (void)sendScrollX:(float)x y:(float)y deltaX:(NSInteger)deltaX
              deltaY:(NSInteger)deltaY;
- (void)sendWindowsKeyCode:(NSUInteger)keyCode isDown:(BOOL)isDown;
- (void)sendKeyChord:(NSUInteger)keyCode modifiers:(NSArray<NSNumber *> *)modifiers;
- (void)sendText:(NSString *)text;
- (void)sendCommittedText:(NSString *)text;
- (void)switchToDisplay:(NSInteger)displayIndex;
+ (BOOL)activatePlaybackAudio;
- (void)setMicrophoneRequest:(uint32_t)request windows:(BOOL)windows;
- (void)setAudioEnabled:(BOOL)enabled;
- (void)sendClipboardText:(NSString *)text completion:(void (^)(BOOL success))completion;
- (void)sendFileAtURL:(NSURL *)fileURL;
- (void)sendSecureAttentionSequence;
- (void)sendPrivacyCommand:(BOOL)enable
                      lock:(BOOL)lock
           blockLocalInput:(BOOL)blockLocalInput
                 requestID:(uint32_t)requestID;

@end

NS_ASSUME_NONNULL_END
