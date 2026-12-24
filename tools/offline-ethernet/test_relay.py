"""End-to-end relay tests with synthetic data and loopback HTTP servers only."""
import contextlib
import http.client
import io
import json
import threading
import unittest
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urljoin, urlsplit

from relay import make_server, origin

LOCAL = "127.0.0.1"


class Provider(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        path = urlsplit(self.path).path
        allowed, blocked = self.server.origins
        status, kind, extra = 200, "application/octet-stream", {}
        if path == "/player_api.php":
            kind = "application/json"
            body = json.dumps([{"stream_icon": host + "/icon.png"}
                               for host in (allowed, blocked)]).encode()
        elif path == "/live/raw.m3u8":
            kind, body = "video/mp2t", b"G" + bytes(187)
        elif path.endswith(".m3u8"):
            kind = "application/vnd.apple.mpegurl"
            body = (f"#EXTM3U\n#EXTINF:4,\npart.ts\n#EXTINF:4,\n"
                    f"{blocked}/denied.ts\n#EXT-X-ENDLIST\n").encode()
        elif path in ("/live/yes", "/live/no"):
            host = allowed if path == "/live/yes" else blocked
            status, extra, body = 302, {"Location": host + "/icon.png"}, b""
        elif path == "/icon.png":
            kind, body = "image/png", self.server.role.encode()
        elif path == "/live/sample/secret-pass/part.ts":
            kind, body = "video/mp2t", b"local segment"
        elif path.startswith("/movie/") and self.headers.get("Range") == "bytes=2-5":
            status, kind, body = 206, "video/mp4", b"2345"
            extra = {"Content-Range": "bytes 2-5/10"}
        else:
            return self.send_error(404)
        self.send_response(status)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        for name, value in extra.items():
            self.send_header(name, value)
        self.end_headers()
        self.wfile.write(body)


class RelayTests(unittest.TestCase):
    @classmethod
    def start(cls, server):
        thread = threading.Thread(target=server.serve_forever, args=(0.02,), daemon=True)
        thread.start()
        cls.addClassCleanup(server.server_close)
        cls.addClassCleanup(thread.join, 2)
        cls.addClassCleanup(server.shutdown)
        return f"http://{LOCAL}:{server.server_port}"

    @classmethod
    def setUpClass(cls):
        servers = [ThreadingHTTPServer((LOCAL, 0), Provider) for _ in range(3)]
        cls.upstream, cls.cdn, cls.blocked = map(cls.start, servers)
        for server, role in zip(servers, ("origin", "cdn", "blocked")):
            server.origins, server.role = (cls.cdn, cls.blocked), role
        cls.base = cls.start(make_server(cls.upstream, [cls.cdn], bind=LOCAL, port=0, client=LOCAL))
        cls.denied = cls.start(make_server(cls.upstream, bind=LOCAL, port=0, client="127.0.0.2"))

    def get(self, path, expected=200, headers=None, base=None, follow=True):
        base = base or self.base
        url = urlsplit(urljoin(base, path))
        self.assertEqual((url.scheme, url.netloc), ("http", urlsplit(base).netloc))
        with contextlib.closing(http.client.HTTPConnection(LOCAL, url.port, timeout=3)) as conn:
            conn.request("GET", url.geturl()[len(base):], headers=headers or {})
            response = conn.getresponse()
            if follow and response.status in (301, 302, 303, 307, 308):
                return self.get(response.getheader("Location"), expected, base=base, follow=False)
            self.assertEqual(response.status, expected)
            return response.read(), response.headers

    def test_artwork(self):
        data, _ = self.get("/player_api.php?username=sample&password=secret-pass&action=get_live_streams")
        first, second = json.loads(data)
        self.assertEqual(self.get(first["stream_icon"])[0], b"cdn")
        self.assertEqual(second["stream_icon"], "")

    def test_playlist(self):
        data, _ = self.get("/live/sample/secret-pass/1.m3u8")
        good, bad = [line for line in data.decode().splitlines() if line and not line.startswith("#")]
        self.assertEqual(self.get(good)[0], b"local segment")
        self.assertEqual(urlsplit(bad).path, "/__blocked")
        self.get(bad, 403)

    def test_redirect_policy(self):
        self.assertEqual(self.get("/live/yes")[0], b"cdn")
        self.get("/live/no", 403)

    def test_range_and_private_logs(self):
        output = io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
            data, headers = self.get("/movie/sample/secret-pass/99.mp4?key=private-key",
                                     206, {"Range": "bytes=2-5"})
        self.assertEqual(data, b"2345")
        self.assertEqual(headers["Content-Range"], "bytes 2-5/10")
        for sensitive in ("/movie/", "sample", "secret-pass", "private-key", self.upstream):
            self.assertNotIn(sensitive, output.getvalue())

    def test_raw_transport_has_no_lost_prefix(self):
        self.assertEqual(self.get("/live/raw.m3u8")[0], b"G" + bytes(187))

    def test_excluded_origins(self):
        for value in ("https://user:pass@example.org", "http://*.example.net",
                      "https://example.org/api", "https://example.org/?token=secret",
                      "https://cdn.nintendo.net", "http://nintendo.com", "file:///tmp"):
            with self.assertRaises(ValueError):
                origin(value, config=True)

    def test_client_restriction(self):
        self.get("/player_api.php", 403, base=self.denied)


if __name__ == "__main__":
    unittest.main()
