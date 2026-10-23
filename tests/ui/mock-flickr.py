#!/usr/bin/env python3
#
# mock-flickr.py -- Minimal fake Flickr server for frogr's UI tests
#
# Copyright (C) 2026 Mario Sanchez Prada
#
# This program is free software; you can redistribute it and/or
# modify it under the terms of version 3 of the GNU General Public
# License as published by the Free Software Foundation.
#
# Serves just enough of the Flickr REST, upload and OAuth endpoints for
# frogr to authorize an account, fetch sets/groups/tags and upload
# pictures. Signatures are not checked. Every request is appended as a
# JSON line to the log file, so tests can check what frogr sent.
#
# Usage: mock-flickr.py <port-file> <log-file>
#
# The port the server listens on is written to <port-file>. A GET to
# /_control?upload_delay=<seconds> delays every upload response, which
# is useful to test cancelling an upload in progress.

import email.parser
import email.policy
import json
import sys
import threading
import time
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

USER_NSID = "12345678@N00"
USERNAME = "frogrtester"
FULLNAME = "Frogr Tester"

PHOTOSETS = [("72157600000000001", "Holidays", 12),
             ("72157600000000002", "Family", 3)]
GROUPS = [("11111111@N01", "Frog Lovers", 1500),
          ("22222222@N02", "Ponds of the World", 42)]
TAGS = ["frog", "pond", "green", "summer"]

state = {"upload_delay": 0.0, "next_photo_id": 1000, "next_set_id": 1}
state_lock = threading.Lock()
log_lock = threading.Lock()


def rsp(body=""):
    return '<?xml version="1.0" encoding="utf-8" ?>\n<rsp stat="ok">%s</rsp>' % body


def rest_response(method, params):
    if method == "flickr.auth.oauth.checkToken":
        return rsp('<oauth><token>%s</token><perms>write</perms>'
                   '<user nsid="%s" username="%s" fullname="%s"/></oauth>'
                   % (params.get("oauth_token", ""), USER_NSID, USERNAME, FULLNAME))
    if method == "flickr.auth.oauth.getAccessToken":
        return rsp('<auth><access_token oauth_token="access-token" '
                   'oauth_token_secret="access-secret"/></auth>')
    if method == "flickr.people.getUploadStatus":
        return rsp('<user id="%s" ispro="0"><username>%s</username>'
                   '<bandwidth maxbytes="1073741824" maxkb="1048576" usedbytes="0" usedkb="0" '
                   'remainingbytes="1073741824" remainingkb="1048576"/>'
                   '<filesize maxbytes="209715200" maxkb="204800"/>'
                   '<videosize maxbytes="1073741824" maxkb="1048576"/>'
                   '<videos uploaded="0" remaining="lots"/></user>' % (USER_NSID, USERNAME))
    if method == "flickr.photosets.getList":
        sets = "".join('<photoset id="%s" primary="1" secret="s" server="1" photos="%d">'
                       '<title>%s</title><description>The %s set</description></photoset>'
                       % (i, n, t, t) for i, t, n in PHOTOSETS)
        return rsp('<photosets>%s</photosets>' % sets)
    if method == "flickr.photosets.create":
        with state_lock:
            set_id = "7215760000000%04d" % (100 + state["next_set_id"])
            state["next_set_id"] += 1
        return rsp('<photoset id="%s" url="http://localhost/%s"/>' % (set_id, set_id))
    if method == "flickr.groups.pools.getGroups":
        groups = "".join('<group nsid="%s" name="%s" admin="0" privacy="3" photos="%d"/>'
                         % (i, n, p) for i, n, p in GROUPS)
        return rsp('<groups>%s</groups>' % groups)
    if method == "flickr.tags.getListUser":
        tags = "".join('<tag>%s</tag>' % t for t in TAGS)
        return rsp('<who id="%s"><tags>%s</tags></who>' % (USER_NSID, tags))
    if method == "flickr.photos.getInfo":
        return rsp('<photo id="%s" secret="s" server="1" license="0" rotation="0">'
                   '<title>photo</title><description/>'
                   '<visibility ispublic="1" isfriend="0" isfamily="0"/></photo>'
                   % params.get("photo_id", "0"))
    if method == "flickr.photos.geo.getLocation":
        return rsp('<photo id="%s"><location latitude="0" longitude="0" accuracy="16"/></photo>'
                   % params.get("photo_id", "0"))
    # flickr.photosets.addPhoto, flickr.groups.pools.add, flickr.photos.licenses.setLicense,
    # flickr.photos.geo.setLocation, flickr.photos.setDates... just need an 'ok'.
    return rsp()


def parse_multipart(headers, body):
    message = email.parser.BytesParser(policy=email.policy.HTTP).parsebytes(
        b"Content-Type: " + headers["Content-Type"].encode() + b"\r\n\r\n" + body)
    fields = {}
    for part in message.iter_parts():
        name = part.get_param("name", header="content-disposition")
        if part.get_filename():
            fields[name] = "<file %s, %d bytes>" % (part.get_filename(),
                                                    len(part.get_payload(decode=True)))
        else:
            fields[name] = part.get_payload(decode=True).decode("utf-8")
    return fields


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        pass

    def record(self, entry):
        with log_lock, open(self.server.log_path, "a") as f:
            f.write(json.dumps(entry) + "\n")

    def reply(self, body, content_type="text/xml"):
        data = body.encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", content_type + "; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def handle_request(self, params):
        path = urllib.parse.urlparse(self.path).path

        if path == "/_control":
            with state_lock:
                if "upload_delay" in params:
                    state["upload_delay"] = float(params["upload_delay"])
            self.reply("ok", "text/plain")
            return

        self.record({"path": path, "params": params})

        if path.endswith("/oauth/request_token"):
            self.reply("oauth_callback_confirmed=true&oauth_token=request-token"
                       "&oauth_token_secret=request-secret", "text/plain")
        elif path.endswith("/oauth/access_token"):
            self.reply("fullname=%s&oauth_token=access-token&oauth_token_secret=access-secret"
                       "&user_nsid=%s&username=%s"
                       % (urllib.parse.quote(FULLNAME), urllib.parse.quote(USER_NSID), USERNAME),
                       "text/plain")
        elif path.endswith("/upload"):
            with state_lock:
                delay = state["upload_delay"]
                photo_id = state["next_photo_id"]
                state["next_photo_id"] += 1
            time.sleep(delay)
            self.reply(rsp("<photoid>%d</photoid>" % photo_id))
        elif path.endswith("/rest"):
            self.reply(rest_response(params.get("method"), params))
        else:
            self.send_error(404)

    def do_GET(self):
        query = urllib.parse.urlparse(self.path).query
        self.handle_request(dict(urllib.parse.parse_qsl(query)))

    def do_POST(self):
        length = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(length)
        content_type = self.headers.get("Content-Type", "")
        if content_type.startswith("multipart/form-data"):
            params = parse_multipart(self.headers, body)
        else:
            params = dict(urllib.parse.parse_qsl(body.decode("utf-8")))
        self.handle_request(params)


def main():
    port_file, log_path = sys.argv[1], sys.argv[2]
    server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    server.log_path = log_path
    with open(port_file, "w") as f:
        f.write(str(server.server_address[1]))
    server.serve_forever()


if __name__ == "__main__":
    main()
