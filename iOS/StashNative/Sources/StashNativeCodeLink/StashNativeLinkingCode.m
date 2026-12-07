#import "StashNativeLinkingCode.h"

static NSString *const StashLinkingPage = @"verify-custom-login";

// The lowercased scheme of an absolute URL (RFC 3986: a letter, then letters, digits, '+', '-' or '.',
// then ':'), or nil when the text has none.
static NSString *StashLinkingScheme(NSString *url) {
    NSUInteger colon = [url rangeOfString:@":"].location;
    if (colon == NSNotFound || colon == 0) return nil;
    for (NSUInteger index = 0; index < colon; index++) {
        unichar c = [url characterAtIndex:index];
        BOOL letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        BOOL other = (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.';
        if (!letter && (index == 0 || !other)) return nil;
    }
    return [url substringToIndex:colon].lowercaseString;
}

static NSString *StashLinkingWithoutFragment(NSString *url) {
    NSUInteger hash = [url rangeOfString:@"#"].location;
    return hash == NSNotFound ? url : [url substringToIndex:hash];
}

// The first decoded value of name in the URL's query; nil if absent or malformed.
static NSString *StashLinkingQueryValue(NSString *url, NSString *name) {
    NSString *rest = StashLinkingWithoutFragment(url);
    NSUInteger start = [rest rangeOfString:@"?"].location;
    if (start == NSNotFound) return nil;
    for (NSString *pair in [[rest substringFromIndex:start + 1] componentsSeparatedByString:@"&"]) {
        NSUInteger equals = [pair rangeOfString:@"="].location;
        NSString *key = equals == NSNotFound ? pair : [pair substringToIndex:equals];
        if (![key.stringByRemovingPercentEncoding isEqualToString:name]) continue;
        return equals == NSNotFound ? @"" : [pair substringFromIndex:equals + 1].stringByRemovingPercentEncoding;
    }
    return nil;
}

static NSString *StashLinkingCodeFromDeepLink(NSString *link) {
    static NSCharacterSet *invalid;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSMutableCharacterSet *set = [[NSCharacterSet whitespaceAndNewlineCharacterSet] mutableCopy];
        [set formUnionWithCharacterSet:NSCharacterSet.controlCharacterSet];
        invalid = [set copy];
#if !__has_feature(objc_arc)
        [set release];
#endif
    });
    NSString *code = StashLinkingQueryValue(link, @"code");
    return code.length && [code rangeOfCharacterFromSet:invalid].location == NSNotFound ? code : nil;
}

@implementation StashNativeLinkingCode
+ (NSString *)codeFromContent:(NSString *)content {
    if (![content isKindOfClass:NSString.class]) return nil;
    NSString *text = [content stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    NSString *scheme = StashLinkingScheme(text);
    if (!scheme) return nil;
    // The game's deep link itself, as the linking page would open it.
    if (![scheme isEqualToString:@"http"] && ![scheme isEqualToString:@"https"]) return StashLinkingCodeFromDeepLink(text);
    NSString *authority = [text substringFromIndex:scheme.length + 1];
    if (![authority hasPrefix:@"//"]) return nil;
    NSString *path = StashLinkingWithoutFragment([authority substringFromIndex:2]);
    NSUInteger query = [path rangeOfString:@"?"].location;
    if (query != NSNotFound) path = [path substringToIndex:query];
    NSUInteger slash = [path rangeOfString:@"/" options:NSBackwardsSearch].location;
    if (slash == NSNotFound ||
        [[path substringFromIndex:slash + 1] caseInsensitiveCompare:StashLinkingPage] != NSOrderedSame) return nil;
    NSString *redirect = StashLinkingQueryValue(text, @"redirect");
    return redirect && StashLinkingScheme(redirect) ? StashLinkingCodeFromDeepLink(redirect) : nil;
}
@end
