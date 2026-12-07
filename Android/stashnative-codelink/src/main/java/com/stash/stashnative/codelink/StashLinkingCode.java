package com.stash.stashnative.codelink;

import java.io.ByteArrayOutputStream;
import java.nio.ByteBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.CodingErrorAction;
import java.nio.charset.StandardCharsets;
import java.util.Locale;

/**
 * Reads the linking code from a webshop QR code. The shop shows the URL of its linking page, for
 * example {@code https://hub.example.com/verify-custom-login?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc%3D},
 * and the page opens the game's deep link {@code game://login?code=abc=}. A QR code holding that
 * deep link directly is accepted too. Either way only {@code abc=} is passed to the host. Other
 * http and https URLs are not linking codes. iOS uses the same rules in
 * {@code StashNativeLinkingCode}.
 *
 * <p>Query values are percent-decoded without turning {@code +} into a space: codes are base64
 * text, where {@code +} is a literal character.
 */
final class StashLinkingCode {
  private static final String LINKING_PAGE = "verify-custom-login";

  private StashLinkingCode() {}

  /** The linking code, or null when the content is not a webshop linking QR code. */
  static String fromContent(String content) {
    if (content == null) {
      return null;
    }
    String text = content.trim();
    String scheme = scheme(text);
    if (scheme == null) {
      return null;
    }
    if (!scheme.equals("http") && !scheme.equals("https")) {
      // The game's deep link itself, as the linking page would open it.
      return codeFromDeepLink(text);
    }
    if (!text.startsWith("//", scheme.length() + 1)) {
      return null;
    }
    String path = withoutQuery(text.substring(scheme.length() + 3));
    int slash = path.lastIndexOf('/');
    if (slash < 0 || !path.substring(slash + 1).equalsIgnoreCase(LINKING_PAGE)) {
      return null;
    }
    String redirect = queryValue(text, "redirect");
    return redirect == null || scheme(redirect) == null ? null : codeFromDeepLink(redirect);
  }

  private static String codeFromDeepLink(String link) {
    String code = queryValue(link, "code");
    return isCode(code) ? code : null;
  }

  /** The first decoded value of {@code name} in the URL's query; null if absent or malformed. */
  private static String queryValue(String url, String name) {
    String rest = withoutFragment(url);
    int start = rest.indexOf('?');
    if (start < 0) {
      return null;
    }
    for (String pair : rest.substring(start + 1).split("&", -1)) {
      int equals = pair.indexOf('=');
      String key = equals < 0 ? pair : pair.substring(0, equals);
      if (name.equals(percentDecode(key))) {
        return equals < 0 ? "" : percentDecode(pair.substring(equals + 1));
      }
    }
    return null;
  }

  private static String withoutFragment(String url) {
    int hash = url.indexOf('#');
    return hash < 0 ? url : url.substring(0, hash);
  }

  private static String withoutQuery(String url) {
    String rest = withoutFragment(url);
    int query = rest.indexOf('?');
    return query < 0 ? rest : rest.substring(0, query);
  }

  /**
   * The lowercased scheme of an absolute URL (RFC 3986: a letter, then letters, digits, '+', '-'
   * or '.', then ':'), or null when the text has none.
   */
  private static String scheme(String url) {
    int colon = url.indexOf(':');
    if (colon <= 0 || !isAsciiLetter(url.charAt(0))) {
      return null;
    }
    for (int index = 1; index < colon; index++) {
      char c = url.charAt(index);
      if (!isAsciiLetter(c) && !(c >= '0' && c <= '9') && c != '+' && c != '-' && c != '.') {
        return null;
      }
    }
    return url.substring(0, colon).toLowerCase(Locale.ROOT);
  }

  private static boolean isAsciiLetter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
  }

  private static boolean isCode(String code) {
    if (code == null || code.isEmpty()) {
      return false;
    }
    for (int index = 0; index < code.length(); ) {
      int c = code.codePointAt(index);
      if (Character.isWhitespace(c) || Character.isSpaceChar(c) || Character.isISOControl(c)
          || Character.getType(c) == Character.FORMAT) {
        return false;
      }
      index += Character.charCount(c);
    }
    return true;
  }

  /** Decodes %XX escapes as UTF-8; null for a malformed escape or invalid UTF-8. */
  private static String percentDecode(String value) {
    if (value.indexOf('%') < 0) {
      return value;
    }
    ByteArrayOutputStream bytes = new ByteArrayOutputStream(value.length());
    for (int index = 0; index < value.length(); index++) {
      char c = value.charAt(index);
      if (c != '%') {
        byte[] encoded = String.valueOf(c).getBytes(StandardCharsets.UTF_8);
        if (Character.isHighSurrogate(c) && index + 1 < value.length()) {
          encoded = value.substring(index, index + 2).getBytes(StandardCharsets.UTF_8);
          index++;
        }
        bytes.write(encoded, 0, encoded.length);
        continue;
      }
      if (index + 2 >= value.length()) {
        return null;
      }
      int high = Character.digit(value.charAt(index + 1), 16);
      int low = Character.digit(value.charAt(index + 2), 16);
      if (high < 0 || low < 0) {
        return null;
      }
      bytes.write(high * 16 + low);
      index += 2;
    }
    try {
      return StandardCharsets.UTF_8.newDecoder()
          .onMalformedInput(CodingErrorAction.REPORT)
          .onUnmappableCharacter(CodingErrorAction.REPORT)
          .decode(ByteBuffer.wrap(bytes.toByteArray())).toString();
    } catch (CharacterCodingException malformed) {
      return null;
    }
  }
}
