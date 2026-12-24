#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Optional OunceTV Xtream relay for a dedicated mac2jb Ethernet cable."""
import argparse
import http.client
import json
import re
import urllib.parse as url
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

MAC, SWITCH, PORT = "192.168.2.2", "192.168.2.1", 8787
MAX_CATALOG = 64 * 1024 * 1024
IMAGE_KEYS = {"cover", "cover_big", "stream_icon", "movie_image"}
REDIRECTS = {301, 302, 303, 307, 308}


def origin(address, *, config=False):
    """Use the same scheme, hostname and effective port for checks and requests."""
    if not address or re.search(r"[\x00-\x20\\\x7f]", address):
        raise ValueError
    parsed = url.urlsplit(address)
    if (parsed.scheme not in ("http", "https") or parsed.username is not None
            or parsed.password is not None or parsed.fragment or not parsed.hostname
            or not re.fullmatch(r"[a-z0-9.-]{1,253}", parsed.hostname)
            or parsed.hostname.endswith(".") or parsed.port == 0):
        raise ValueError
    if any(parsed.hostname == d or parsed.hostname.endswith("." + d)
           for d in ("nintendo.com", "nintendo.net")):
        raise ValueError
    if config and (parsed.path not in ("", "/") or parsed.query):
        raise ValueError
    port = parsed.port or (443 if parsed.scheme == "https" else 80)
    return parsed.scheme, parsed.hostname, port


def make_server(upstream, allowed=(), *, bind=MAC, port=PORT, client=SWITCH):
    destinations = [origin(s, config=True) for s in [upstream, *allowed]]

    def index(address):
        return destinations.index(origin(address))

    class Relay(BaseHTTPRequestHandler):
        timeout = 30

        def log_message(self, *args):
            # Both path and query can contain passwords.
            pass

        def log_request(self, code="-", size="-"):
            if self.client_address[0] == client and isinstance(code, int) and code >= 400:
                print(f"Request failed (HTTP {int(code)}).", flush=True)

        def local(self, source, value, *, image=False):
            base = f"http://{bind}:{self.server.server_port}"
            try:
                if not value:
                    raise ValueError
                absolute = url.urljoin(source, value)
                n = index(absolute)
                parsed = url.urlsplit(absolute)
                path = parsed.path or "/"
                return f"{base}/__origin/{n}{path}" + ("?" + parsed.query if parsed.query else "")
            except ValueError:
                return "" if image else base + "/__blocked"

        def playlist(self, source, body):
            lines = []
            for line in body.decode("utf-8-sig").splitlines():
                if line.lstrip().startswith("#"):
                    line = re.sub(r'\bURI="([^"]*)"', lambda match:
                                  'URI="' + self.local(source, match[1]) + '"', line)
                elif line.strip():
                    line = self.local(source, line.strip())
                lines.append(line)
            return ("\n".join(lines) + "\n").encode()

        def catalog(self, source, body):
            def artwork(item):
                for name in IMAGE_KEYS.intersection(item):
                    if isinstance(item[name], str):
                        item[name] = self.local(source, item[name], image=True)
                return item
            data = json.loads(body, object_hook=artwork)
            return json.dumps(data, ensure_ascii=False, separators=(",", ":")).encode()

        def do_GET(self):
            if self.client_address[0] != client or self.path.startswith("/__blocked"):
                return self.send_error(403)
            if not self.path.startswith("/") or self.path.startswith("//") or "\\" in self.path:
                return self.send_error(400)
            self.started = False
            try:
                slot, path = 0, self.path
                if path.startswith("/__origin/"):
                    route = re.fullmatch(r"/__origin/([0-9]{1,4})(/.*)", path)
                    if not route or int(route[1]) >= len(destinations):
                        return self.send_error(403)
                    slot, path = int(route[1]), route[2]
                elif path.split("?", 1)[0] not in ("/player_api.php", "/xmltv.php") and not path.startswith(("/live/", "/movie/", "/series/")):
                    return self.send_error(403)
                protocol, host, number = destinations[slot]
                address = f"{protocol}://{host}:{number}{path}"
                for _ in range(4):
                    if (address := self.fetch(address)) is None:
                        return
                self.send_error(502)
            except (ValueError, UnicodeError, RecursionError):
                if not self.started:
                    self.send_error(403)
            except (OSError, http.client.HTTPException):
                if not self.started:
                    self.send_error(502)
            finally:
                self.close_connection = True

        def fetch(self, address):
            scheme, host, number = destinations[index(address)]
            parsed = url.urlsplit(address)
            transport = http.client.HTTPSConnection if scheme == "https" else http.client.HTTPConnection
            conn = transport(host, number, timeout=30)
            try:
                headers = {"User-Agent": "OunceTV/1.00", "Accept-Encoding": "identity"}
                for key in ("Range", "If-Range"):
                    if key in self.headers:
                        headers[key] = self.headers[key]
                target = url.urlunsplit(("", "", parsed.path or "/", parsed.query, ""))
                conn.request("GET", target, headers=headers)
                response = conn.getresponse()
                if response.status in REDIRECTS:
                    location = response.getheader("Location")
                    if not location:
                        return self.send_error(502)
                    return url.urljoin(address, location)
                if not 200 <= response.status < 300:
                    return self.send_error(response.status if 400 <= response.status <= 599 else 502)
                mime = response.getheader("Content-Type", "application/octet-stream")
                if response.getheader("Content-Encoding", "identity").lower() != "identity":
                    return self.send_error(502)
                catalog = self.path.split("?", 1)[0] == "/player_api.php"
                # A .m3u8 URL can yield an unbounded TS stream. Inspect the
                # signature before buffering, and retain every byte for passthrough.
                maybe_playlist = ("mpegurl" in mime.lower() or parsed.path.lower().endswith(".m3u8")
                                  or self.path.split("?", 1)[0].lower().endswith(".m3u8"))
                prefix = response.read(10) if maybe_playlist and not catalog else b""
                playlist = prefix.startswith((b"#EXTM3U", b"\xef\xbb\xbf#EXTM3U"))
                body = None
                if catalog or playlist:
                    if response.status != 200:
                        return self.send_error(502)
                    body = prefix + response.read(MAX_CATALOG + 1 - len(prefix))
                    if len(body) > MAX_CATALOG:
                        return self.send_error(502)
                    body = self.catalog(address, body) if catalog else self.playlist(address, body)
                    mime = "application/json" if catalog else "application/vnd.apple.mpegurl"
                self.started = True
                self.send_response(response.status)
                self.send_header("Content-Type", mime)
                if body is not None:
                    self.send_header("Content-Length", str(len(body)))
                else:
                    for key in ("Content-Length", "Content-Range", "Accept-Ranges", "ETag", "Last-Modified"):
                        if response.getheader(key) is not None:
                            self.send_header(key, response.getheader(key))
                self.send_header("Connection", "close")
                self.end_headers()
                if body is not None:
                    self.wfile.write(body)
                else:
                    if prefix:
                        self.wfile.write(prefix)
                    while chunk := response.read1(65536):
                        self.wfile.write(chunk)
            finally:
                conn.close()

    return ThreadingHTTPServer((bind, port), Relay)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--upstream", required=True, help="Provider origin, without login, path or query")
    cli.add_argument("--allow-redirect", action="append", default=[], help="One extra trusted media origin per flag")
    args = cli.parse_args()
    try:
        with make_server(args.upstream, args.allow_redirect) as server:
            print(f"OunceTV relay at http://{MAC}:{PORT} for {SWITCH}. Press Ctrl-C to stop.", flush=True)
            server.serve_forever()
    except ValueError:
        cli.error("Check allowed HTTP or HTTPS origins. Omit paths, credentials and queries.")
    except OSError:
        cli.error("Cannot open the Ethernet listener. Check Offline Ethernet and port 8787.")
    except KeyboardInterrupt:
        pass
