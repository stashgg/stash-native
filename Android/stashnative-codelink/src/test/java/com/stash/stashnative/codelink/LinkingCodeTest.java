package com.stash.stashnative.codelink;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNull;

import org.junit.Test;

/** Webshop linking QR codes. iOS runs the same vectors in ScannerTests.swift; keep both in step. */
public class LinkingCodeTest {
  private static final String CODE = "7RbnFq_zSBXt0th5MIiWJ_iFFkFwv-vG21ASk4I-Ch3ToNXVjcVyEwgxQ4emYW3"
      + "NInR-ll2uTC1l5Tb3I3kObmvh5ywkJSRahe5FsgzsVbMrVWDaUP0=";
  private static final String PAGE = "https://hub.tacticusgame.com/verify-custom-login?redirect=";
  private static final String SHOP = "https://hub.example.com/verify-custom-login?redirect=";

  private static final String[][] VALID = {
      {PAGE + "tacticusshop%3A%2F%2Flogin%3Fcode%3D" + CODE.replace("=", "%3D"), CODE},
      {PAGE + "tacticusshop%3a%2f%2flogin%3fcode%3d" + CODE.replace("=", "%3d"), CODE},
      {PAGE + "tacticusshop%3A%2F%2Flogin%3Fcode%3D" + CODE.replace("=", "%3D") + "\n", CODE},
      {"  " + PAGE + "tacticusshop%3A%2F%2Flogin%3Fcode%3D" + CODE.replace("=", "%3D") + "\r\n", CODE},
      {"tacticusshop://login?code=" + CODE, CODE},
      {SHOP + "game%3A%2F%2Flogin%3Fcode%3Dabc%253D", "abc="},
      {SHOP + "game%3A%2F%2Flogin%3Fcode%3Da%252Bb%3D", "a+b="},
      {SHOP + "game%3A%2F%2Flogin%3Fcode%3Da%2Bb", "a+b"},
      {SHOP + "game://login?code=a+b", "a+b"},
      {SHOP + "tacticusshop://login?code=abc=", "abc="},
      {"https://hub.example.com/verify-custom-login?lang=en&redirect="
          + "game%3A%2F%2Flogin%3Fsource%3Dshop%26code%3Dabc%26next%3D1&utm=x", "abc"},
      {SHOP + "game%3A%2F%2Flogin%3Fcode%3Dabc%23inner#outer", "abc"},
      {"HTTPS://hub.example.com/Verify-Custom-Login?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc", "abc"},
      {"http://hub.example.com/shop/verify-custom-login?redirect=game%3A%2F%2Fauth%3Fcode%3Dabc",
          "abc"},
      {"game://login?code=abc%3D", "abc="},
      {"Game.App-1://auth/callback?state=1&code=abc&next=2#top", "abc"},
  };

  private static final String[] INVALID = {
      "",
      "   ",
      "hello world",
      CODE,
      "https://example.com/",
      "https://example.com/login?code=abc",
      "https://hub.example.com/verify-custom-login?code=abc",
      SHOP,
      "https://hub.example.com/verify-custom-login",
      SHOP + "game%3A%2F%2Flogin%3Fstate%3D1",
      SHOP + "abc",
      SHOP + "game%3A%2F%2Flogin%3Fcode%3D",
      SHOP + "game%3A%2F%2Flogin%3Fcode%3Dab%ZZ",
      SHOP + "game%3A%2F%2Flogin%3Fcode%3Dab%25Z",
      SHOP + "game%3A%2F%2Flogin%3Fcode%3Dab%E9",
      "ftp://hub.example.com/verify-custom-login?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc",
      SHOP + "game%3A%2F%2Flogin%3Fcode%3Da%2520b",
      "game://login?code=a%20b",
      "game://login?state=1",
      "game://login?code=",
      "https://hub.example.com/verify-custom-login-x?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc",
      "https://hub.example.com/verify-custom-login/extra?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc",
      "https:hub.example.com/verify-custom-login?redirect=game%3A%2F%2Flogin%3Fcode%3Dabc",
  };

  @Test public void linkingPagesAndDeepLinksYieldOnlyTheCode() {
    for (String[] vector : VALID) {
      assertEquals(vector[0], vector[1], StashLinkingCode.fromContent(vector[0]));
    }
  }

  @Test public void otherContentIsNotALinkingCode() {
    assertNull(StashLinkingCode.fromContent(null));
    for (String content : INVALID) {
      assertNull(content, StashLinkingCode.fromContent(content));
    }
  }
}
