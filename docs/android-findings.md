# What was inside Android

Findings from a static analysis of **one** projector's memory, build
`HY300_Android11_8_202507021647-release-keys`. Other units may differ. User data
was encrypted, so we cannot say whether anything had actually been downloaded or
sent before the analysis.

- **`WanApp`**: hidden, with system-level permissions, starts at boot. Its code can
  download other code from remote servers, run it, and install apps without asking.
  It also sends device data such as the MAC and local IP address.
- **The preinstalled app store** contains the same mechanism, and has microphone
  and camera permissions.
- **Updates**: two separate update systems, one of them from Adups. The projector
  accepts update packages signed with a publicly known test key.
- **The preinstalled Disney+ app** is not signed by Disney.
- **`Magis`**, a video app with obfuscated code, and a factory test app.
- **"Internet Adb"**: the switch is in the menu, but the lines that would start the
  service are disabled.

After removing these components, we watched the projector for about 10 minutes on an
isolated network with no internet access. It only looked for Google, YouTube,
Netflix, the time servers and sites suggested by the browser. That is a good sign,
not a guarantee: the test was short and offline, and 12 vendor servers were already
blocked on the projector itself.
