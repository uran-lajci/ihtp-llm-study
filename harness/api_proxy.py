#!/usr/bin/env python3
"""Egress control for a development session.

The session sandbox has no network interface except loopback. The only way out is
a Unix socket bound into the sandbox, served on the host by this proxy, which
accepts HTTP CONNECT to an allowlist of host:port pairs and nothing else.

  host side:     api_proxy.py serve   --socket S --allow api.anthropic.com:443 --log L
  sandbox side:  api_proxy.py forward --socket S --listen 127.0.0.1:3128

Inside the sandbox HTTPS_PROXY=http://127.0.0.1:3128 points Claude Code at the
forwarder. Every CONNECT attempt (allowed or denied) is logged as one JSON line.
"""
import argparse
import asyncio
import json
import os
import time


async def pipe(reader, writer):
    try:
        while data := await reader.read(65536):
            writer.write(data)
            await writer.drain()
    except (ConnectionError, asyncio.CancelledError):
        pass
    finally:
        try:
            writer.close()
        except Exception:
            pass


async def splice(r1, w1, r2, w2):
    await asyncio.gather(pipe(r1, w2), pipe(r2, w1))


def serve(args):
    allow = {a.lower() for a in args.allow}
    logf = open(args.log, "a", buffering=1)

    def record(**kw):
        logf.write(json.dumps({"t": round(time.time(), 3), **kw}) + "\n")

    async def handle(reader, writer):
        try:
            head = await asyncio.wait_for(reader.readuntil(b"\r\n\r\n"), 30)
        except Exception:
            writer.close()
            return
        line = head.split(b"\r\n", 1)[0].decode("latin-1")
        parts = line.split()
        target = parts[1].lower() if len(parts) >= 2 else ""
        if len(parts) < 3 or parts[0] != "CONNECT" or target not in allow:
            record(event="denied", request=line[:300])
            writer.write(b"HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\n\r\n")
            await writer.drain()
            writer.close()
            return
        host, port = target.rsplit(":", 1)
        try:
            ur, uw = await asyncio.wait_for(asyncio.open_connection(host, int(port)), 30)
        except Exception as e:
            record(event="upstream_error", target=target, error=str(e)[:200])
            writer.write(b"HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\n\r\n")
            await writer.drain()
            writer.close()
            return
        record(event="allowed", target=target)
        writer.write(b"HTTP/1.1 200 Connection Established\r\n\r\n")
        await writer.drain()
        await splice(reader, writer, ur, uw)

    async def main():
        if os.path.exists(args.socket):
            os.unlink(args.socket)
        server = await asyncio.start_unix_server(handle, path=args.socket)
        os.chmod(args.socket, 0o600)
        record(event="start", allow=sorted(allow))
        async with server:
            await server.serve_forever()

    asyncio.run(main())


def forward(args):
    host, port = args.listen.rsplit(":", 1)

    async def handle(reader, writer):
        try:
            ur, uw = await asyncio.open_unix_connection(args.socket)
        except Exception:
            writer.close()
            return
        await splice(reader, writer, ur, uw)

    async def main():
        server = await asyncio.start_server(handle, host, int(port))
        async with server:
            await server.serve_forever()

    asyncio.run(main())


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="mode", required=True)
    s = sub.add_parser("serve")
    s.add_argument("--socket", required=True)
    s.add_argument("--allow", nargs="+", required=True)
    s.add_argument("--log", required=True)
    f = sub.add_parser("forward")
    f.add_argument("--socket", required=True)
    f.add_argument("--listen", default="127.0.0.1:3128")
    a = p.parse_args()
    serve(a) if a.mode == "serve" else forward(a)
