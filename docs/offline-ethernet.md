# Use OunceTV with a Mac and offline Ethernet

[Download OunceTV.nro](https://github.com/JMUtechnologies/OunceTV/releases/download/v1.00-preview.1/OunceTV.nro) · [Download the optional Mac relay](https://github.com/JMUtechnologies/OunceTV/releases/download/v1.00-preview.1/relay.py) · [Return to OunceTV](../README.md)

Use this setup for an **Xtream account** when your Switch 2 has a direct cable to a Mac and no general internet connection. The Mac needs its own internet connection, usually Wi-Fi. If your console can already reach your IPTV service, you can skip the relay and enter your provider directly in OunceTV.

```text
Switch 2 dock  ── dedicated Ethernet ──  Mac  ── Wi-Fi ──  IPTV service
192.168.2.1                         192.168.2.2
                                    mac2jb on ports 53 and 80
                                    OunceTV relay on port 8787
```

## 1. Start the wired connection

1. Leave **Internet Sharing** off on the Mac. Use a direct Ethernet cable between the Mac's Ethernet adapter and the Switch dock or wired adapter. Keep the Mac's Wi-Fi connected. Disable automatic connection to saved Wi-Fi networks on the Switch.
2. Use a [mac2jb version with Offline Ethernet](https://github.com/cpypwn/mac2jb#direct-offline-ethernet). In the Mac connection menu choose **Offline Ethernet**, select the wired adapter and choose **Start offline Ethernet**. macOS may prompt for administrator access to add a temporary address and run the local responder.
3. On Switch 2, open the wired connection settings. Enter these manual values from the mac2jb guide.

| Wired setting | Value |
|---|---|
| IP address | `192.168.2.1` |
| Subnet mask | `255.255.255.0` |
| Gateway | `192.168.2.2` |
| Primary and secondary DNS | `192.168.2.2` in both fields |
| Proxy and IPv6 | Off |

4. Run the wired connection test. Look for **Switch request received** in mac2jb or a request from `192.168.2.1` in its Offline Ethernet log. A ready indicator only shows that the Mac's responder started.
5. In Mac Terminal, check forwarding without changing it.

   ```sh
   sysctl net.inet.ip.forwarding net.inet6.ip6.forwarding
   ```

   Both values should be **0**. If either is 1 or the Mac shares its internet connection, stop and check your network configuration before relying on isolation. Avoid a Wi-Fi network that also uses the same 192.168.2.0/24 subnet.

## 2. Put OunceTV on the Switch

Download the prebuilt [OunceTV.nro](https://github.com/JMUtechnologies/OunceTV/releases/download/v1.00-preview.1/OunceTV.nro). Use an existing compatible Switch 2 homebrew launcher. No compiler is needed.

- For OunceShell, start its FTP server and check the address displayed on the console. With the layout above, use an FTP client on your Mac to connect to `ftp://192.168.2.1:1337` if the server shows port 1337. Create the `OunceTV` folder under `switch` and transfer the file in binary mode. Stop FTP once the transfer finishes.
- For a card install, use your normal safe SD transfer method. The [release ZIP](https://github.com/JMUtechnologies/OunceTV/releases/download/v1.00-preview.1/OunceTV-1.00.zip) includes the `switch/OunceTV/` folder. Only this folder belongs on the console.

The final path is **`sdmc:/switch/OunceTV/OunceTV.nro`**. When updating, close OunceTV first and replace only the NRO. Keep your `config` folder private. Use a separate folder from KaiVideo or earlier private builds.

## 3. Start the relay on the Mac

Download [relay.py](https://github.com/JMUtechnologies/OunceTV/releases/download/v1.00-preview.1/relay.py) to Downloads. It runs under Python 3.9 or newer using the standard library. Keep this script on your Mac. The optional ZIP also includes a copy under `Mac/`.

In Terminal, replace `https://provider.example` with **only** your provider's server origin including its scheme and any required port. Do not paste a playlist URL, API path, username or password into Terminal.

```sh
cd ~/Downloads
python3 relay.py --upstream https://provider.example
```

Leave the Terminal window open and keep the Mac awake while watching. The startup line should show `http://192.168.2.2:8787`. This helper passes video bytes through without encoding or resizing. No FFmpeg installation or second relay port is required.

## 4. Sign in on the console

1. Open **OunceTV → Settings → IPTV** and select **Xtream**.
2. For **Address**, type **`http://192.168.2.2:8787`** exactly. Use the Mac address here. Port 1337 is only for file transfer.
3. Enter your provider's username and password in OunceTV. Select **Load the channels** and then press **X** until IPTV appears.
4. Test one live channel and one movie. Press **Down** during playback for statistics. In **Live TV**, **Films** or **Series**, use **Y** for categories.

## How filtering works

- **mac2jb** handles local DNS and the connection test. Its offline responder answers known test names locally and rejects unknown lookups. The Mac does not need to route the console's general internet traffic.
- **The optional relay** listens only on the Mac's dedicated Ethernet address and accepts one source IP. It fetches Xtream catalogs, media, artwork and guide requests using the Mac's connection. It checks the scheme, hostname and port for redirects and HLS links. It omits unapproved artwork and refuses unapproved destinations. The script also rejects `nintendo.com`, `nintendo.net` and their subdomains as relay origins.
- A source address check is a limited filter. The dedicated link uses unencrypted HTTP and carries login information. Keep it off shared networks. Prefer HTTPS upstream. Each additional origin is trusted to receive media requests, which may contain credentials. The relay does not inspect or sanitize video content.
- Neither component can guarantee that the console has no other network path or prevent system or microSD prompts. Check Wi-Fi, IPv6, forwarding and Internet Sharing separately.

If channels load but playback or images fail, ask the provider which exact media and artwork origins it uses. Stop the relay with **Control-C** and add only the origins you trust. For example, replace all the sample domains below.

```sh
python3 relay.py --upstream https://provider.example \
  --allow-redirect https://media.example \
  --allow-redirect https://images.example
```

Each flag permits one exact origin. A different scheme, port or subdomain needs its own entry. HTTP upstreams expose data in transit. Do not add wildcard domains or turn on Internet Sharing to resolve a blocked image.

## Troubleshooting

| Symptom | Check |
|---|---|
| Cannot open the listener | Start Offline Ethernet first. Check for an existing listener with `lsof -nP -iTCP:8787 -sTCP:LISTEN`. Run only one relay. |
| Could not resolve host | Check the full numeric address in OunceTV, including `http://`, all four numbers and `:8787`. The provider hostname belongs on the Mac. |
| HTTP 403 or missing logos | Check the console address and approved media or image origins. A provider can also refuse a request. |
| HTTP 407 or 511 | Check whether the Mac's internet connection or an intermediary needs sign-in. The status alone cannot identify which server issued it. |
| HTTP 502 | Check provider availability, certificate validity and the upstream address. Some providers use formats or headers this example does not support. |
| Lists load but a channel stalls | Check another channel and compare dropped frames and network waits in [diagnostics](diagnostics.md). HEVC 4K can exceed real-time software decoding speed. |

When finished, exit OunceTV, press **Control-C** in the relay window, then stop the mac2jb responder and use **Restore Mac Ethernet**. The setup does not require changing system DNS on the Mac.

[mac2jb instructions](https://github.com/cpypwn/mac2jb#direct-offline-ethernet) · [Apple Internet Sharing settings](https://support.apple.com/guide/mac-help/share-internet-connection-mac-network-users-mchlp1540/mac) · [Relay source](../tools/offline-ethernet/relay.py) · [Privacy and reporting](../SECURITY.md)
