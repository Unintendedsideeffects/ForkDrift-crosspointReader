# SD Web Plugins

Browser-side plugins loaded from the SD card. A plugin is a folder of static
files; adding, changing, or removing one needs no firmware rebuild and no
reflash. Open **http://&lt;device-ip&gt;/plugins/sd** to see them.

Compile-gated behind `ENABLE_SD_WEB_PLUGINS`, off by default. Enable it in the
configurator or build the `full` profile. Measured cost: ~16 KB flash, no
additional static RAM.

This is distinct from the Lua plugins under `/plugins/` on the SD card
(`PluginListActivity`), which run *on the device*. SD web plugins run in your
browser and reach the device only through the API below.

## Layout

```
/.crosspoint/webplugins/
  my-plugin/
    plugin.js        # required
    manifest.json    # optional
    assets/...       # anything else the plugin wants
```

The folder name is the plugin name and must match `[A-Za-z0-9_-]{1,32}` — it
becomes a directory name, so separators and dot segments are rejected outright.

## manifest.json

```json
{
  "title": "My Plugin",
  "mount": "settings",
  "hosts": ["192.168.86.25:2300", "example.com"]
}
```

| Field | Default | Meaning |
|-------|---------|---------|
| `title` | folder name | Heading shown on the plugins page |
| `mount` | `settings` | `settings` or `files` — which page the plugin appears under |
| `hosts` | *(empty)* | Hosts this plugin may reach via `relay` / `fetchToSd` |

**`hosts` is an allowlist, and an absent or empty one means no network access.**
Matching is exact on host and port. An entry without a port matches only the
scheme's default port, so `example.com` covers `https://example.com` and
`https://example.com:443` but not `https://example.com:8443`. Subdomains are
never implied: `example.com` does not cover `sub.example.com`.

The plugins page shows each plugin's declared hosts, so a user can see what a
plugin is permitted to contact without opening the manifest.

## plugin.js

Call `CrossPoint.registerPlugin` with a render function. It receives a container
element and an `api` object scoped to your plugin.

```js
CrossPoint.registerPlugin((el, api) => {
  el.innerHTML = '<button id="go">Fetch status</button><pre id="out"></pre>';

  el.querySelector('#go').onclick = async () => {
    const resp = await api.relay('GET', 'http://192.168.86.25:2300/api/status');
    el.querySelector('#out').textContent = resp.status + '\n' + resp.body;
  };
});
```

### api

| Call | Does |
|------|------|
| `api.name` | This plugin's name |
| `api.hosts` | The declared host allowlist |
| `api.relay(method, url, headers, body)` | Device makes the request. Resolves to `{status, body, headers}`, where `headers` is an ordered list of `[name, value]` pairs so every `Set-Cookie` survives. Methods: GET, POST, PUT, DELETE. |
| `api.cookiesFrom(resp, existing)` | Folds `Set-Cookie` values from a relay response into a `Cookie` header string, so you can carry a session across calls |
| `api.fetchToSd(url, dest)` | Streams a URL straight to `dest` inside your plugin folder, without it passing through the heap or the browser |
| `api.writeFile(path, base64)` | Writes into your plugin folder |
| `api.pluginFile(name)` | URL for one of your own files, for `<img>` or `fetch` |

Paths given to `fetchToSd` and `writeFile` are relative to your plugin folder and
are checked before use — absolute paths and `..` segments are refused, so a
plugin cannot reach another plugin's files, the user's books, or firmware state.

These calls cannot create or replace `manifest.json` or any `.js`, `.mjs`, `.svg`,
`.html`, `.htm`, or `.xhtml` file; attempts to write to these targets return HTTP 403.
A plugin's code and manifest are installed by copying them directly to the SD card.

## Why go through the device at all

Two reasons, and they are the same two reasons the allowlist exists:

- **CORS.** A page served from the device cannot `fetch` your LAN services
  directly unless those services opt in. `relay` sidesteps that because the
  request originates on the device.
- **Position.** The device is on the LAN and stays awake on the charger, so it
  can reach things your browser may not, and can pull large files to SD without
  a round trip through the browser.

Both are also why an unrestricted relay would be a poor idea: it would turn the
reader into an open proxy for anything dropped on the SD card. Hence: declare
your hosts.

## Limits

| Thing | Cap |
|-------|-----|
| Plugins listed | 12 |
| `manifest.json` | 2 KB |
| Relay request body | 32 KB |
| Relay response body | 64 KB |
| `writeFile` body | 256 KB |

`fetchToSd` streams and is not subject to the response cap.

## Security notes

- TLS peer certificates are **not** verified — there is no CA bundle on the
  device, which is true of every HTTPS path in this firmware, not just this one.
  The host allowlist, not TLS, is what constrains a plugin's reach.
- Plugin assets are served with a content type derived from their extension, and
  `.html` deliberately is not mapped — an HTML asset is served as
  `application/octet-stream` so it cannot execute in the web UI's origin.
- `plugin.js` runs in the web UI's origin with full access to the device's other
  API routes. The allowlist bounds where a plugin can send data, not what it can
  do locally. **Only install plugins you trust**, the same as any browser
  extension.
- The device web server has no authentication. Anything reachable on your
  network can list and load plugins.
