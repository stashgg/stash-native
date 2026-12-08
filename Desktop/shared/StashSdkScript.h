// window.stash_sdk for the desktop hosts. The bridge is a contract shared with the mobile SDKs:
// iOS StashBridgeScript() in StashNativeViewUtils.m and Android StashWebViewUtils.JS_SDK_SCRIPT.
// The page sees the same methods with the same arguments everywhere; docs/stash-sdk-js.md is
// the spec of record, and a change here is mirrored in both mobile scripts and documented there.
//
// One body and one transport prelude per OS. WKWebView posts to
// window.webkit.messageHandlers[name] and answers getTelemetry through a reply handler; WebView2
// posts {type, data} to window.chrome.webview and answers getTelemetry with a posted
// stashTelemetryReply message. A call that fails inside the wrapper (an order JSON.stringify
// cannot serialize) is ignored, as on Android. The script only runs in the top document:
// WKUserScript is added forMainFrameOnly, WebView2 runs document-created scripts in every frame,
// so the guard is in the script itself, and the hosts take messages from the top document only.
#ifndef STASH_SDK_SCRIPT_H
#define STASH_SDK_SCRIPT_H

// Message names shared by the script and both hosts' dispatch. Internal: pages call stash_sdk.
#define STASH_SDK_MSG_PAYMENT_SUCCESS      "stashPaymentSuccess"
#define STASH_SDK_MSG_PAYMENT_FAILURE      "stashPaymentFailure"
#define STASH_SDK_MSG_LOCK                 "stashPurchaseProcessing"
#define STASH_SDK_MSG_UNLOCK               "stashProcessingCompleted"
#define STASH_SDK_MSG_EXPAND               "stashExpand"
#define STASH_SDK_MSG_COLLAPSE             "stashCollapse"
#define STASH_SDK_MSG_EXTERNAL_PAYMENT     "stashExternalPayment"
#define STASH_SDK_MSG_OPEN_LINK            "stashOpenLink"
#define STASH_SDK_MSG_TRIGGER_HAPTIC       "stashTriggerHaptic"
#define STASH_SDK_MSG_TELEMETRY            "stashTelemetry"
#define STASH_SDK_MSG_WINDOW_CLOSE         "stashWindowClose"
// WebView2 only: the host's answer to STASH_SDK_MSG_TELEMETRY, {type, id, json}.
#define STASH_SDK_MSG_TELEMETRY_REPLY      "stashTelemetryReply"

// Transport: post(name, data) and telemetry() returning a Promise of the parsed object.
#define STASH_SDK_SCRIPT_PRELUDE_WEBKIT \
    "var post=function(n,d){window.webkit.messageHandlers[n].postMessage(d);};" \
    "var telemetry=function(){return new Promise(function(resolve,reject){" \
    "  try{window.webkit.messageHandlers." STASH_SDK_MSG_TELEMETRY ".postMessage({})" \
    "    .then(function(v){return JSON.parse(v);}).then(resolve,reject);}catch(e){reject(e);}});};"
#define STASH_SDK_SCRIPT_PRELUDE_WEBVIEW2 \
    "var post=function(n,d){window.chrome.webview.postMessage({type:n,data:d});};" \
    "var pending={},seq=0;" \
    "window.chrome.webview.addEventListener('message',function(e){" \
    "  var m=e.data;if(!m||m.type!=='" STASH_SDK_MSG_TELEMETRY_REPLY "'||!pending[m.id])return;" \
    "  var p=pending[m.id];delete pending[m.id];" \
    "  if(typeof m.json==='string'){try{p.resolve(JSON.parse(m.json));}catch(x){p.reject(x);}}" \
    "  else{p.reject(new Error('Stash telemetry is unavailable'));}});" \
    "var telemetry=function(){return new Promise(function(resolve,reject){" \
    "  try{var id=++seq;pending[id]={resolve:resolve,reject:reject};" \
    "    post('" STASH_SDK_MSG_TELEMETRY "',{id:id});}catch(e){reject(e);}});};"

// Body: the mobile 3.1 surface. lock/unlock keep their older names as aliases, as on mobile.
#define STASH_SDK_SCRIPT_BODY \
    "var s=window.stash_sdk=window.stash_sdk||{};" \
    "function send(n,d){try{post(n,d);}catch(e){}}" \
    "s.onPaymentSuccess=function(o){var p;" \
    "  try{p=o==null?'':typeof o==='string'?o:JSON.stringify(o);}catch(e){return;}" \
    "  send('" STASH_SDK_MSG_PAYMENT_SUCCESS "',p);};" \
    "s.onPaymentFailure=function(){send('" STASH_SDK_MSG_PAYMENT_FAILURE "',{});};" \
    "s.lock=s.onPurchaseProcessing=function(){send('" STASH_SDK_MSG_LOCK "',{});};" \
    "s.unlock=s.onProcessingCompleted=function(){send('" STASH_SDK_MSG_UNLOCK "',{});};" \
    "s.expand=function(){send('" STASH_SDK_MSG_EXPAND "',{});};" \
    "s.collapse=function(){send('" STASH_SDK_MSG_COLLAPSE "',{});};" \
    "s.externalBrowser=function(u,o){send('" STASH_SDK_MSG_EXTERNAL_PAYMENT "',{url:u==null?'':String(u)," \
    "  keepOpen:o===true||!!(o&&o.keepOpen===true)});};" \
    "s.openExternalBrowser=function(u){s.externalBrowser(u);};" \
    "s.openLink=function(u){send('" STASH_SDK_MSG_OPEN_LINK "',u==null?'':String(u));};" \
    "s.triggerHaptic=function(t){send('" STASH_SDK_MSG_TRIGGER_HAPTIC "',{type:t===1||t==='long'?'long':'short'});};" \
    "s.getTelemetry=function(){return telemetry();};" \
    "try{window.close=function(){send('" STASH_SDK_MSG_WINDOW_CLOSE "',{});};}catch(e){}"

#define STASH_SDK_SCRIPT_WITH_PRELUDE(prelude) \
    "(function(){" \
    "if(window!==window.top)return;" \
    prelude \
    STASH_SDK_SCRIPT_BODY \
    "})();"

#define STASH_SDK_SCRIPT_WEBKIT   STASH_SDK_SCRIPT_WITH_PRELUDE(STASH_SDK_SCRIPT_PRELUDE_WEBKIT)
#define STASH_SDK_SCRIPT_WEBVIEW2 STASH_SDK_SCRIPT_WITH_PRELUDE(STASH_SDK_SCRIPT_PRELUDE_WEBVIEW2)

// Dark card: pins html/body to the card colour and color-scheme.
// %s-free on purpose: hosts splice the hex in with StashDesktopTheme::darkCardScript().
#define STASH_SDK_DARK_CARD_SCRIPT_PREFIX \
    "(function(){var BG='"
#define STASH_SDK_DARK_CARD_SCRIPT_SUFFIX \
    "';" \
    "function paint(){try{" \
    "var e=document.documentElement;if(e){e.style.setProperty('background-color',BG,'important');e.style.setProperty('color-scheme','dark','important');}" \
    "var b=document.body;if(b){b.style.setProperty('background-color',BG,'important');b.style.setProperty('color-scheme','dark','important');}" \
    "var h=document.head;if(h&&!h.querySelector('meta[name=color-scheme]')){var m=document.createElement('meta');m.setAttribute('name','color-scheme');m.setAttribute('content','dark');h.insertBefore(m,h.firstChild);}" \
    "}catch(x){}}" \
    "paint();" \
    "document.addEventListener('readystatechange',function(){if(document.readyState==='interactive'||document.readyState==='complete')paint();});" \
    "document.addEventListener('DOMContentLoaded',paint);" \
    "})();"

#endif
