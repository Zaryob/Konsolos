#!/usr/bin/env python3
"""greetd'nin IPC protokolünü taklit eden küçük sunucu.

Giriş ekranını gerçek greetd ve PAM olmadan masaüstünde denemek için.
Kullanım:
  tools/mock-greetd.py /tmp/greetd.sock --user pi:raspberry [--otp 123456]
  GREETD_SOCK=/tmp/greetd.sock build/cmake/greeter/konsolos-greeter --window

Gelen istekleri tek satırlık JSON olarak yazar (parolalar yazılmaz).
start_session gelince oturum komutunu yazar ve çıkar.
"""
import argparse
import json
import os
import socket
import struct
import sys


def recv_msg(conn):
    head = b""
    while len(head) < 4:
        chunk = conn.recv(4 - len(head))
        if not chunk:
            return None
        head += chunk
    (length,) = struct.unpack("=I", head)  # yerel bayt sırası
    body = b""
    while len(body) < length:
        chunk = conn.recv(length - len(body))
        if not chunk:
            return None
        body += chunk
    return json.loads(body.decode("utf-8"))


def send_msg(conn, obj):
    data = json.dumps(obj).encode("utf-8")
    conn.sendall(struct.pack("=I", len(data)) + data)


def log(event, **fields):
    print(json.dumps({"event": event, **fields}, ensure_ascii=False), flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("socket")
    ap.add_argument("--user", action="append", default=[], help="kullanici:parola")
    ap.add_argument("--otp", help="parola sonrası sorulacak görünür kod")
    args = ap.parse_args()
    users = dict(u.split(":", 1) for u in args.user)

    if os.path.exists(args.socket):
        os.unlink(args.socket)
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    srv.bind(args.socket)
    srv.listen(1)
    log("listening", socket=args.socket)

    conn, _ = srv.accept()
    log("greeter_connected")
    user = None
    step = None
    while True:
        msg = recv_msg(conn)
        if msg is None:
            log("greeter_disconnected")
            return 2
        kind = msg.get("type")
        if kind == "create_session":
            user = msg.get("username")
            log("create_session", username=user)
            step = "password"
            send_msg(conn, {"type": "auth_message", "auth_message_type": "secret",
                            "auth_message": "Password: "})
        elif kind == "post_auth_message_response":
            log("post_auth_message_response", step=step, has_response="response" in msg)
            if step == "password":
                if users.get(user) == msg.get("response"):
                    if args.otp:
                        step = "otp"
                        send_msg(conn, {"type": "auth_message", "auth_message_type": "visible",
                                        "auth_message": "Doğrulama kodu:"})
                    else:
                        step = "done"
                        send_msg(conn, {"type": "success"})
                else:
                    step = None
                    send_msg(conn, {"type": "error", "error_type": "auth_error",
                                    "description": "pam_authenticate: AUTH_ERR"})
            elif step == "otp":
                if msg.get("response") == args.otp:
                    step = "done"
                    send_msg(conn, {"type": "success"})
                else:
                    step = None
                    send_msg(conn, {"type": "error", "error_type": "auth_error",
                                    "description": "otp"})
            else:
                send_msg(conn, {"type": "error", "error_type": "error",
                                "description": "beklenmeyen yanıt"})
        elif kind == "cancel_session":
            log("cancel_session")
            step = None
            send_msg(conn, {"type": "success"})
        elif kind == "start_session":
            if step != "done":
                send_msg(conn, {"type": "error", "error_type": "error",
                                "description": "oturum doğrulanmadı"})
                continue
            log("start_session", username=user, cmd=msg.get("cmd"), env=msg.get("env"))
            send_msg(conn, {"type": "success"})
            # Gerçek greetd, greeter kapanınca oturumu başlatır.
            leftover = recv_msg(conn)
            log("greeter_exited" if leftover is None else "unexpected_message")
            return 0
        else:
            log("unknown_request", type=kind)
            send_msg(conn, {"type": "error", "error_type": "error",
                            "description": "bilinmeyen istek"})


if __name__ == "__main__":
    sys.exit(main())
