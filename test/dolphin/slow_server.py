"""Serves a folder slowly, to leave the game in the middle of a download: slow_server.py <folder> <port> <KB/s>"""
import functools, http.server, sys, time

class Slow(http.server.SimpleHTTPRequestHandler):
    def copyfile(self, source, out):
        while block := source.read(4096):
            out.write(block)
            time.sleep(4 / float(sys.argv[3]))

http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[2])), functools.partial(Slow, directory=sys.argv[1])).serve_forever()
