# Web Server Guide

This guide explains how to use CrossPoint Reader's built-in web server for file
transfer, device settings, Wi-Fi/OPDS management, and SD-card font management.

## Overview

The web server is available while the device is in **File Transfer** or
**Calibre Wireless** mode. It can:

- Upload, download, rename, move, and delete files on the SD card
- Create folders
- Edit many device settings from a browser
- Manage saved Wi-Fi networks and OPDS servers
- Upload and delete `.cpfont` SD-card font families
- Accept WebDAV clients and Calibre wireless uploads
- **Use a remote keyboard** on your phone or computer for faster text entry on-device (see [Remote Control](./remote-control.md))

The server does not require authentication. Use it only on trusted private
networks or in hotspot mode when you control who is connected.

## Starting File Transfer

1. From the Home screen, select **File Transfer**.
2. Choose one of the available modes:

| Mode | Use when |
|------|----------|
| **Join Network** | You want the reader to join an existing Wi-Fi network. |
| **Calibre Wireless** | You want to receive books from the CrossPoint Calibre plugin workflow. |
| **Create Hotspot** | You want the reader to create its own open Wi-Fi network. |

## Join Network Mode

1. Select **Join Network**.
2. Pick a 2.4 GHz Wi-Fi network from the scan results.
3. Enter the password if prompted.
4. Save credentials if you want the reader to reconnect automatically next time.

After connection, the reader shows:

- The connected SSID
- A QR code for the web URL
- The direct IP URL, for example `http://192.168.1.102/`
- The mDNS fallback URL, usually `http://crosspoint.local/`

Use either URL from a phone, tablet, or computer on the same network.

- **Signal strength bars** (`||||`, `|||`, `||`, `|`) - Shows connection quality
- **`*` symbol** - Indicates the network is password-protected (secured)
- **`+` symbol** - Indicates you have previously saved credentials for this network
## Create Hotspot Mode

1. Select **Create Hotspot**.
2. Connect your phone or computer to the open Wi-Fi network:

```text
CrossPoint-Reader
```

3. Open the URL shown on the reader. `http://crosspoint.local/` is preferred
   when supported; the fallback IP is typically `http://192.168.4.1/`.

The reader displays one QR code for joining the hotspot and another QR code for
opening the web interface.

## Calibre Wireless Mode

Calibre Wireless starts the same web server in station mode, then displays setup
instructions and upload progress on the reader. Use this mode with the
CrossPoint Calibre plugin or other clients that speak the documented WebSocket
upload protocol.

For Calibre OPDS browsing, add `/opds` to the catalog URL when configuring an
OPDS server.

## Web Interface

The browser UI has four primary pages.

### Home

The Home page shows firmware status, network mode, IP address, device type,
uptime, and free heap.

### File Manager

The File Manager page can:

- Browse SD-card folders
- Upload files, using WebSocket upload when available and HTTP upload as a fallback
- Create folders
- Download files
- Rename files
- Move files into existing folders
- Delete one or more selected files or empty folders, hidden ones included
  (shown when **Show Hidden Files** is on)

Existing files with the same name are overwritten by uploads. When EPUB files
are overwritten, moved, renamed, or deleted through the web server, the matching
book cache is cleared so stale metadata is not reused.

### Settings

The Settings page exposes many firmware settings in the browser. It also has
cards for:

- Saved Wi-Fi networks
- OPDS servers

Passwords are accepted when adding or editing entries, but saved passwords are
not returned by the API.

### Fonts

The Fonts page lists installed SD-card font families and lets you upload
`.cpfont` files. Upload files from one font family at a time. The server validates
the font family name, filename, and `.cpfont` magic bytes before accepting the
upload.

Installed fonts appear in **Settings > Reader > Font Family** after the font
registry refreshes.

## Command Line Use

Power users can use `curl`, WebDAV clients, or WebSocket clients while the web
server is running.

**Warning:** Deletion is permanent and cannot be undone!

**Note:** Folders must be empty before they can be deleted.

#### Moving Files

1. Click the **📂** (folder) icon next to any file
2. Enter a folder name or select one from the dropdown
3. Click **Move** to relocate the file

**Note:** Typing in a nonexistent folder name will result in the following error: "Failed to move: Destination not found"

#### Renaming Files

1. Click the **✏️** (pencil) icon next to any file
2. Enter a file name (must not contain characters \" * : < > ? / \\ | and must not be . or ..)
3. Click **Rename** to permanently rename the file

### Remote Keyboard Input Page

When the CrossPoint reader shows a keyboard for text input (e.g., for a Wi-Fi password or search), you can use your computer or phone's browser for faster typing.

1.  On your computer or phone, open a web browser.
2.  Navigate to `http://<device-ip>/remote-input`.
3.  The page will connect to your device and show a text box.
4.  Type in the browser, and the text will appear on your CrossPoint.

**QR Code:** To make this easier, the device will display a **QR code** when the keyboard is open. Scan it with your phone to open the remote input page directly.

**Automatic Hotspot:** If your device is not connected to Wi-Fi and the Android app is not connected via USB, CrossPoint Reader will **automatically start its own Wi-Fi hotspot** when a text field is focused. Connect your phone to this hotspot (the SSID and password will be shown on the device) to access the `/remote-input` page.

---

## Command Line File Management

For power users, you can manage files directly from your terminal using `curl` while the device is in File Upload mode. Detailed documentation can be found [here](./webserver-endpoints.md). 

## Security Notes

- The HTTP server runs on port 80.
- The WebSocket upload server runs on port 81.
- There is no authentication.
- Anyone on the same network can access the web interface while it is running.
- The server stops when you exit File Transfer or Calibre Wireless mode.
- Hotspot mode creates an open network for connectivity fallback; disconnect when done.

### Cross-site protection

To prevent malicious web pages on the same LAN from making cross-site requests or performing DNS-rebinding attacks against the device API, incoming requests are gated by `RequestOriginPolicy`:

- **Refusal (HTTP 403):** Requests with foreign hostnames or mismatched origins receive HTTP `403 Forbidden` ("Cross-site request refused").
- **Allowed Host forms:** The request `Host` header must be an IPv4 literal (e.g. `192.168.1.50`), `localhost`, or end in `.local` (e.g. `crosspoint.local`). Any foreign domain name is rejected.
- **Origin matching:** When an `Origin` header is attached by a browser, its target host and port must match the request's `Host` header (with implicit port 80). Cross-origin requests and `Origin: null` are rejected.
- **Native clients unaffected:** Clients that send no `Origin` header (such as the Android app, `curl`, and local scripts) are unaffected as long as they target an allowed host.
- **No CORS preflight response:** The device does not answer CORS preflights (`OPTIONS`); this silence ensures browsers will not dispatch non-simple cross-origin requests.

## Tips

1. Use **Create Hotspot** when no trusted network is available.
2. Prefer `crosspoint.local` when available, but keep the displayed IP address as a fallback.
3. Move closer to the router if upload progress stalls in Join Network mode.
4. Upload custom fonts through the Fonts page or copy them to `/.fonts/` or `/fonts/` on the SD card.
5. Exit File Transfer mode when finished to conserve battery.

## Related Documentation

- [User Guide](../USER_GUIDE.md)
- [Webserver Endpoints](./webserver-endpoints.md)
- [SD Card Fonts](./sd-card-fonts.md)
- [Troubleshooting](./troubleshooting.md)
