# Security

The app does not connect to the internet, has no accounts and sends nothing anywhere. The microphone is used to notice that somebody is speaking: the sound is not stored. The app saves only the number of her hearts.

- **While the app runs, whatever computer is on the end of its USB cable can control it**, read its log, and send it files, through Espressif's ESP-Iris. We install and measure it that way. This is a hobby project, so don't treat it as a locked-down product.
- **Packs are checked before they are used**: every offset, size and checksum, in `pack.c`, and the tests feed it damaged ones. If you find a damaged file that gets past it, please report it.

To report a problem privately, use **Report a vulnerability** under the repository's Security tab. For anything else, open an issue.
