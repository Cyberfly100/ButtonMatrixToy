# Serves the built Simulator on this computer, for build.sh.

import functools
import http.server
import pathlib
import sys


class Handler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        # Otherwise a browser may mix files of an earlier build with new ones.
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()


port = int(sys.argv[1])
build = pathlib.Path(__file__).parent / "build"
handler = functools.partial(Handler, directory=build)
with http.server.ThreadingHTTPServer(("localhost", port), handler) as server:
    print(f"Serving it at http://localhost:{port}/ until Ctrl+C", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
