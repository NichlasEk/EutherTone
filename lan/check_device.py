"""Verify just the two static resources from the assembled board in Firefox."""
import argparse
import hashlib
import ipaddress
import os
import socket

from playwright.sync_api import Error as BrowserError, sync_playwright


NAME = "euthertone.local"
# These fingerprints are for the uncompressed HTTP bodies in the verified
# physical v2 readback. Offsets in flash are 0x1e6854 and 0x1e3914.
FILES = (
    ("/tone.txt", 65, "c3707a9e6e093c2479d3ee4c9ecb843b6ae69c615931115ca3308af9db7a8a00"),
    ("/", 12092, "0191257c1623e042fcd7f9e570fd7cfc5ceaa50bf8826ef7f635654bc0d3b5e5"),
)


def verify(page, origin):
    """Fetch the signature first. Stop on any unexpected content."""
    for path, size, expected in FILES:
        url = origin + path
        response = page.goto(url, wait_until="load", timeout=12000)
        if response is None or response.url != url or response.status != 200:
            raise ValueError(f"Oväntat HTTP-svar på {url}")
        data = response.body()
        if len(data) != size or hashlib.sha256(data).hexdigest() != expected:
            raise ValueError(f"Innehållet på {url} avviker från EutherTone på U3")
        print(f"{url}  HTTP 200  {size} byte  SHA-256 OK", flush=True)


def check_browser(origin):
    allowed = {origin + path for path, _, _ in FILES}

    def restrict(route):
        req = route.request
        if req.url in allowed and req.method == "GET" and not req.redirected_from:
            route.continue_()
        else:
            route.abort()

    with sync_playwright() as pw:
        browser = pw.firefox.launch(executable_path=os.getenv("FIREFOX_BIN"),
                                    firefox_user_prefs={"network.proxy.type": 0})
        try:
            page = browser.new_page(java_script_enabled=False, service_workers="block")
            page.route("**/*", restrict)
            verify(page, origin)
        finally:
            browser.close()


def run():
    parser = argparse.ArgumentParser(description="Jämför boxens två statiska sidor med U3 i Firefox.")
    parser.add_argument("--ip", type=ipaddress.IPv4Address,
                        help="IPv4-adress för euthertone enligt hemroutern")
    args = parser.parse_args()
    target = str(args.ip) if args.ip else NAME
    try:
        addr = ipaddress.IPv4Address(socket.gethostbyname(target))
        if not addr.is_private or addr.is_loopback or addr.is_unspecified or addr.is_reserved:
            raise ValueError(f"Väntade en lokal adress för boxen, fick {addr}")
        print(f"{target}  IPv4 {addr}", flush=True)
        check_browser("http://" + target)
    except socket.gaierror:
        parser.exit(1, f"{NAME} kunde inte slås upp. Kontrollera DHCP-listan och använd --ip.\n")
    except (BrowserError, OSError, ValueError) as error:
        parser.exit(1, f"Kontrollen avbröts. {error}\n")


if __name__ == "__main__":
    run()
