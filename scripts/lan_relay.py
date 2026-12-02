"""Resends this machine's Remastered LAN broadcasts (UDP 24298) to peers on other networks.

Usage and the traps it avoids: docs/lan-over-internet.md."""
import argparse
import heapq
import select
import socket
import subprocess
import time

PORT = 24298


def reuse_socket():
    """A UDP socket that can share the lobby port with the game."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEPORT, 1)
    return s


def local_addresses():
    """This machine's IPv4 addresses, so its own resent broadcasts are recognised."""
    out = subprocess.run(["ip", "-4", "-o", "addr"], capture_output=True, text=True).stdout
    return {line.split()[3].split("/")[0] for line in out.splitlines()}


def main():
    """Listens for the game's lobby broadcasts and resends each to the peers given on the command line."""
    ap = argparse.ArgumentParser()
    ap.add_argument("--via", default="100.100.100.100",
                    help="an address on the overlay network; pins the send socket's source to it")
    ap.add_argument("--delay", type=float, default=0.0,
                    help="seconds to hold each packet, so the overlay copy arrives after the LAN one")
    ap.add_argument("-v", "--verbose", action="store_true")
    ap.add_argument("peers", nargs="+", help="peer addresses to receive the broadcasts")
    a = ap.parse_args()

    mine = local_addresses()
    rx = reuse_socket()
    rx.bind(("255.255.255.255", PORT))
    tx = reuse_socket()
    tx.bind(("0.0.0.0", PORT))
    tx.connect((a.via, 9))
    print(f"relaying broadcasts from {sorted(mine)} via {tx.getsockname()[0]}:{PORT} to {a.peers}, "
          f"delay {a.delay}s", flush=True)

    queue = []
    seq = 0
    sent = 0
    last = time.time()
    while True:
        timeout = max(0.0, queue[0][0] - time.time()) if queue else 5
        ready, _, _ = select.select([rx], [], [], timeout)
        if ready:
            data, src = rx.recvfrom(65535)
            if src[0] in mine:
                heapq.heappush(queue, (time.time() + a.delay, seq, data))
                seq += 1
        while queue and queue[0][0] <= time.time():
            _, _, data = heapq.heappop(queue)
            for p in a.peers:
                tx.sendto(data, (p, PORT))
            sent += 1
            if a.verbose:
                print(time.strftime("%T"), "fwd", len(data), flush=True)
        if time.time() - last > 30:
            print(time.strftime("%T"), "forwarded", sent, flush=True)
            last = time.time()


if __name__ == "__main__":
    main()
