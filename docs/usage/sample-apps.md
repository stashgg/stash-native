---
title: Sample Apps
nav_order: 2
description: Build and run the iOS and Android sample apps.
---

# Sample Apps

Sample apps are not included in the distributed packages. Clone or download the [Stash Native repository](https://github.com/stashgg/stash-native) and follow the instructions below to build the native iOS and Android samples.

```sh
git clone https://github.com/stashgg/stash-native.git
```

The samples are native Android / iOS apps. The [Unity](https://github.com/stashgg/stash-unity) and [Unreal Engine](https://github.com/stashgg/stash-unreal) bindings include their own sample scenes as part of the package.

![Sample apps on iPhone and Android](../assets/images/sample-apps-dark.png)

## iOS

Open `iOS/Sample/StashNativeSample/StashNativeSample.xcodeproj` in Xcode 27.1, choose a simulator, and run the `StashNativeSample` scheme. To run on a device, set your team and a bundle identifier of your own under **Signing & Capabilities**.

## Android

With JDK 17 installed and `ANDROID_HOME` pointing to the Android SDK, run from `Android/`:

```sh
./gradlew :sample:installDebug
```
{: .platform-android }

This builds the sample and installs it on the connected device or emulator. You can also open `Android/` in Android Studio and run the `sample` configuration.

## Sample Shop tab

Besides the test screens, both samples have a **Sample Shop** tab: a mock game store with four products. Tapping a price creates a checkout link with the selected instance (the bundled test instance unless you pick another on the **Instances** tab) and opens it in the checkout card with the options set on the **Settings** tab, the same card the **Test** tab opens. The shop has no settings of its own and follows the app's orientation, including the Settings tab's landscape lock. It fills the screen and lays its cards out for it: one row in landscape, a 2x2 grid in portrait. A successful purchase adds its items to a local inventory shown in the top bar.

The sample signs the checkout link request inside the app so it works on its own. In a game, your backend creates the link.
