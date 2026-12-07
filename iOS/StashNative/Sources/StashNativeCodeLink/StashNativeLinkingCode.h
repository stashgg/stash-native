#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/**
 * Reads the linking code from a webshop QR code. The shop shows the URL of its linking page, for example
 * https://hub.example.com/verify-custom-login?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc%3D, and the page opens
 * the game's deep link game://login?code=abc=. A QR code holding that deep link directly is accepted too.
 * Either way only abc= reaches the host. Other http and https URLs are not linking codes. Android uses the
 * same rules in StashLinkingCode.
 *
 * Query values are percent-decoded without turning '+' into a space: codes are base64 text, where '+' is a
 * literal character.
 */
@interface StashNativeLinkingCode : NSObject
/** The linking code, or nil when the content is not a webshop linking QR code. */
+ (nullable NSString *)codeFromContent:(nullable NSString *)content;
@end

NS_ASSUME_NONNULL_END
