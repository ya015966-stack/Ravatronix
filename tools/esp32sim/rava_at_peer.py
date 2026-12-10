#!/usr/bin/env python3
"""Deterministic read-only A7670E AT peer for esp32sim's Unix-socket BoardModel."""

from __future__ import annotations

import argparse
import json
import os
import socket
import sys
from dataclasses import dataclass


@dataclass
class A7670Scenario:
    """Small, deterministic read-only modem scenario used by the firmware test."""

    cpin_queries: int = 0
    cereg_queries: int = 0

    def response_for(self, command: str) -> str:
        command = command.strip().upper()
        if command == "AT":
            return "\r\nOK\r\n"
        if command == "ATI":
            return "\r\nSIMCOM A7670E\r\nOK\r\n"
        if command == "AT+CPIN?":
            self.cpin_queries += 1
            state = "READY" if self.cpin_queries >= 3 else "NOT READY"
            return f"\r\n+CPIN: {state}\r\n\r\nOK\r\n"
        if command == "AT+CEREG?":
            self.cereg_queries += 1
            status = 1 if self.cereg_queries >= 3 else 2
            return f"\r\n+CEREG: 0,{status}\r\n\r\nOK\r\n"
        if command == "AT+CSQ":
            return "\r\n+CSQ: 20,99\r\n\r\nOK\r\n"
        return "\r\nERROR\r\n"


class SocketPeer:
    def __init__(self, path: str, rx_pin: int, baud: int) -> None:
        self.path = path
        self.rx_pin = rx_pin
        self.baud = baud
        self.scenario = A7670Scenario()
        self.command_buffer = bytearray()
        self.pending: list[tuple[int, bytes]] = []
        self.latency_ns = 1_000_000

    @staticmethod
    def send_line(conn: socket.socket, payload: dict) -> None:
        conn.sendall((json.dumps(payload, separators=(",", ":")) + "\n").encode())

    def collect_commands(self, message: dict) -> None:
        if message.get("port") != 1:
            return
        try:
            self.command_buffer.extend(bytes.fromhex(message.get("data", "")))
        except ValueError as exc:
            raise RuntimeError("invalid UART hex payload") from exc

        while b"\r" in self.command_buffer:
            raw, _, remainder = self.command_buffer.partition(b"\r")
            self.command_buffer = bytearray(remainder)
            command = raw.decode("ascii", errors="replace").strip()
            if not command:
                continue
            response = self.scenario.response_for(command).encode("ascii")
            t_end = int(message.get("t_end", message.get("t", 0)))
            self.pending.append((t_end + self.latency_ns, response))
            print(f"[rava-at-peer] command={command!r}", flush=True)

    def serve(self) -> None:
        try:
            os.unlink(self.path)
        except FileNotFoundError:
            pass

        server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        server.bind(self.path)
        server.listen(1)
        print(f"[rava-at-peer] listening socket={self.path}", flush=True)
        conn, _ = server.accept()
        with conn:
            reader = conn.makefile("rb")
            first = reader.readline()
            if not first:
                raise RuntimeError("emulator disconnected before hello")
            hello = json.loads(first)
            if hello.get("type") != "hello" or hello.get("chip") != "esp32s3":
                raise RuntimeError(f"unexpected emulator hello: {hello!r}")
            self.send_line(conn, {
                "type": "hello",
                "version": 1,
                "name": "ravatronix-a7670e-mock",
                "quiet_until": 0,
                "latency": self.latency_ns,
                "uarts": [1],
            })

            for raw in reader:
                message = json.loads(raw)
                kind = message.get("type")
                if kind == "uart_tx":
                    self.collect_commands(message)
                elif kind == "sync":
                    now = int(message["t"])
                    still_pending = []
                    for due, payload in self.pending:
                        # Keep response timing deterministic and never violate latency.
                        delivery = max(due, now + self.latency_ns)
                        self.send_line(conn, {
                            "type": "uart_rx",
                            "t": delivery,
                            "pin": self.rx_pin,
                            "baud": self.baud,
                            "bits": 10,
                            "data": payload.hex(),
                        })
                        still_pending.append((delivery, payload))
                    self.pending.clear()
                    next_time = min((item[0] for item in still_pending), default=None)
                    self.send_line(conn, {
                        "type": "done",
                        "quiet_until": next_time,
                        "latency": self.latency_ns,
                    })
                    # A response has been scheduled into the emulator's future queue.
                elif kind == "reset":
                    print(f"[rava-at-peer] guest_reset cause={message.get('cause')}", flush=True)
                elif kind == "stop":
                    print("[rava-at-peer] emulator_stop", flush=True)
                    break
        server.close()
        try:
            os.unlink(self.path)
        except FileNotFoundError:
            pass


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--socket", required=True)
    parser.add_argument("--rx-pin", type=int, default=47)
    parser.add_argument("--baud", type=int, default=115200)
    args = parser.parse_args()
    SocketPeer(args.socket, args.rx_pin, args.baud).serve()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
