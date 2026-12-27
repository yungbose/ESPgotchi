# Security

The app does not connect to the internet, has no accounts and sends nothing anywhere. The microphone is used to notice that somebody is speaking: sound is not stored. All she remembers is her hearts.

Two things to know:

- **While the app runs, whatever computer is on the end of its USB cable can control it**, read its log, and send it files, through Espressif's ESP-Iris. That is how it is installed and measured. It is a hobby build and not a locked-down product.
- **Packs are checked before they are used**: every offset, size and checksum, in `pack.c`, and the tests feed it damaged ones. If you find a file that gets past it, that is a bug we want to hear about.

To report a problem privately, use **Report a vulnerability** under the repository's Security tab. For anything else, open an issue.
