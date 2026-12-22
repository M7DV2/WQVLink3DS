<h1 align="center">WQVLink3DS</h1>

<p align="center">
  Transfer photos from your Casio WQV camera watch using your Nintendo 3DS.
</p>

<p align="center">
  <a href="https://github.com/M7DV2/WQVLink3DS/releases/latest">
    <img src="https://img.shields.io/github/v/release/M7DV2/WQVLink3DS?style=flat-square" alt="Latest release">
  </a>
  <a href="LICENSE">
    <img src="https://img.shields.io/badge/License-MIT-blue?style=flat-square" alt="MIT License">
  </a>
</p>

## About

WQVLink3DS is a Nintendo 3DS homebrew application that uses the system's built-in infrared port to retrieve photographs from Casio WQV camera watches.

It acts as a bridge between your watch and your computer, eliminating the need for the original Casio PC software or a dedicated infrared adapter.

With built-in wireless photo sharing, the entire process can be completed without removing the SD card or launching another application.

<p align="center">
  <img src="screenshots/main-menu.png" width="320" alt="WQVLink3DS main menu">
</p>

## Demonstration

<p align="center">
  <a href="https://www.youtube.com/watch?v=Im81GeRCLUA">
    <img src="https://img.youtube.com/vi/Im81GeRCLUA/hqdefault.jpg" width="420" alt="Video demonstration">
  </a>
</p>

<p align="center">
  <a href="https://www.youtube.com/watch?v=Im81GeRCLUA">Watch the demonstration on YouTube</a>
</p>

## Compatibility

| Watch Model | Image Type | Status |
| :--- | :--- | :--- |
| Casio WQV-1 | Grayscale | Tested |
| Casio WQV-2 | Grayscale | Untested |
| Casio WQV-3 | Color | Untested |
| Casio WQV-10 | Color | Untested |

> [!IMPORTANT]
> Only the WQV-1 has been tested on actual hardware. Support for the WQV-2, WQV-3 and WQV-10 has been implemented but remains unverified.

<p align="center">
  <img src="screenshots/watch-models.png" width="320" alt="Watch model selection">
</p>

## Installation

1. Download the `.3dsx` file from the [latest release](https://github.com/M7DV2/WQVLink3DS/releases/latest).
2. Copy it to the `/3ds/` directory on your SD card.
3. Launch WQVLink3DS through the Homebrew Launcher.

## Transferring Photographs

1. Select your watch model.
2. Start receiving on the Nintendo 3DS.
3. Enter infrared transfer mode on your watch and select PC.
4. Align the infrared ports of both devices.
5. Start sending photographs from the watch.
6. Keep both devices aligned until the transfer is complete.

The application displays live transfer progress, the number of received photographs, estimated remaining time and elapsed time.

<p align="center">
  <img src="screenshots/transfer-progress.png" width="400" alt="Live transfer progress">
</p>

Photographs are automatically saved with sequential filenames. Duplicate photographs are detected and skipped.

## Photo Gallery

Received photographs can be viewed directly on the Nintendo 3DS using the built-in gallery.

<p align="center">
  <img src="screenshots/gallery.png" width="320" alt="Photo gallery">
</p>

Photographs are stored in the following directory on the SD card:

    /3ds/WQVLink3DS/photos/

WQV-1 photographs are saved as lossless PNG files at their original 120 × 120 resolution with 16 grayscale levels.

No filters, sharpening, smoothing or artificial enhancements are applied.

## Wireless Photo Sharing

WQVLink3DS includes a built-in FTP server that allows you to retrieve photographs directly from your Nintendo 3DS over Wi-Fi.

No separate FTP application is required on the Nintendo 3DS.

### Connecting from your computer

1. Connect your Nintendo 3DS and computer to the same local network.
2. Select **Share Photos** from the main menu, or press **X** in the photo gallery.
3. Open Windows File Explorer on your computer.
4. Enter the FTP address displayed on your Nintendo 3DS into the address bar.
5. Copy your photographs to your computer.
6. Press **B** on the Nintendo 3DS to stop sharing.

The FTP server exposes the photographs folder directly, so there is no need to navigate through the SD card.

### FTP Permissions

Photo sharing is read-only by default.

Remote photo deletion can optionally be enabled through Advanced Settings, allowing you to remove photographs from the Nintendo 3DS after backing them up to your computer.

Uploading, overwriting, renaming and accessing other SD card folders are not permitted.

> [!NOTE]
> FTP connections are unencrypted. Only use photo sharing on trusted local networks.

## Advanced Settings

Optional settings are available for:

- Diagnostic logging.
- Retaining original image captures.
- Adjusting infrared communication parameters.
- Allowing remote photo deletion through FTP.

<p align="center">
  <img src="screenshots/advanced-settings.png" width="320" alt="Advanced settings">
</p>

The default settings are recommended for normal use. Diagnostic logging, original capture retention and FTP deletion are disabled by default.

Settings are retained between application launches and can be restored to their defaults.

## Known Limitations

The watch may occasionally display ERROR after a successful transfer, even when all photographs have been received and saved correctly.

If this happens, check the received photographs before attempting another transfer.

Compatibility with the WQV-2, WQV-3 and WQV-10 remains unverified.

## Feedback

Compatibility reports, bug reports and suggestions are welcome through [GitHub Issues](https://github.com/M7DV2/WQVLink3DS/issues).

Feedback from WQV-2, WQV-3 and WQV-10 owners is particularly appreciated.

## Credits

- Roger Braunstein — WQV Blink and infrared protocol research.
- mtheall and the FTPD project — reference for FTP networking behavior.
- devkitPro and libctru developers.
- The Nintendo 3DS homebrew community.

This project was developed with the assistance of AI, with project direction and hardware testing provided by the maintainer.

## License

Licensed under the [MIT License](LICENSE).

WQVLink3DS is an independent homebrew project and is not affiliated with Casio or Nintendo.
