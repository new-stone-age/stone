"""Static release checks for Stone 0.2.0 Astra GTM. Requires Python 3.9+, Pillow, and Node on PATH."""
import base64
from hashlib import sha256
from html.parser import HTMLParser
from io import BytesIO
import json
from pathlib import Path
import re
import subprocess
from urllib.parse import urlsplit

from PIL import Image

HERE = Path(__file__).resolve().parents[1]
ROOT = HERE.parents[1]

VOID = set("area base br col embed hr img input link meta param source track wbr".split())
CARDS = {
    "astra_hero_1600x900.png": (1600, 900),
    "astra_og_1200x630.png": (1200, 630),
    "astra_architecture_card_1600x900.png": (1600, 900),
}
NATIVE_TARGETS = {
    "elf_x64": (1598, b"\x7fELF"),
    "elf_arm64": (2448, b"\x7fELF"),
    "pe_x64": (2560, b"MZ"),
    "macho_x64": (4244, b"\xcf\xfa\xed\xfe"),
    "macho_arm64": (16628, b"\xcf\xfa\xed\xfe"),
}
STALE_PATTERNS = [
    r"\b" + "car" + r"go\b",
    "tar" + "get/" + "release",
    "241" + r"\s+" + "Rust",
    "stonec_" + r"seed\.c",
    r"\breference\s+" + r"stone\b",
    r"\bstone\s+" + r"0\.1\.0\b",
]


def require(condition, message):
    if not condition:
        raise ValueError(message)


class Page(HTMLParser):
    def __init__(self):
        super().__init__()
        self.opened = []
        self.ids = set()
        self.links = set()
        self.scripts = []
        self.images = set()
        self.tags = 0

    def handle_starttag(self, tag, attrs):
        props = dict(attrs)
        self.tags += 1
        if "id" in props:
            require(props["id"] not in self.ids, f"Duplicate id {props['id']}")
            self.ids.add(props["id"])
        if tag not in VOID:
            self.opened.append(tag)
        if tag == "a":
            self.links.add(props["href"])
        if tag == "link":
            require(props.get("rel") == "icon" and props["href"].startswith("data:"), "Expected local icon")
        if tag == "script":
            require("src" not in props, "External script")
            self.scripts.append([props.get("type", "js"), ""])
        if tag == "img":
            require("alt" in props and props["src"].startswith("data:image/webp;base64,"),
                    "Images need inline data and alt attributes")
            data = base64.b64decode(props["src"].split(",", 1)[1], validate=True)
            with Image.open(BytesIO(data)) as image:
                image.load()
            self.images.add(props["data-art"])
        if tag == "meta" and props.get("property") == "og:image":
            self.links.add(props["content"])

    def handle_endtag(self, tag):
        require(self.opened and self.opened[-1] == tag,
                f"Closing {tag} at {self.getpos()} while inside {self.opened[-3:]}")
        self.opened.pop()

    def handle_data(self, data):
        if self.opened and self.opened[-1] == "script":
            self.scripts[-1][1] += data


def check_stale(label, text):
    for pat in STALE_PATTERNS:
        m = re.search(pat, text, flags=re.IGNORECASE)
        if m is not None:
            raise ValueError(f"Stale pre-selfhost reference {m.group(0)!r} found in {label}")


def check_page():
    parser = Page()
    contents = (HERE / "index.html").read_text()
    check_stale("index.html", contents)
    parser.feed(contents)
    parser.close()
    require(not parser.opened, f"Unclosed tags {parser.opened}")
    require(len(parser.images) == 7, "Missing inline images")
    print(f"HTMLParser balanced {parser.tags} start tags, {len(parser.ids)} unique IDs, 7 inline images")
    require([kind for kind, _ in parser.scripts] == ["application/json", "js"], "Unexpected scripts")
    data = json.loads(parser.scripts[0][1])
    subprocess.run(["node", "--check"], input=parser.scripts[1][1], text=True, check=True)
    print("Embedded JS passed node --check")

    for path in sorted(HERE.glob("*.md")):
        source = path.read_text()
        check_stale(path.name, source)
        parser.links.update(re.findall(r"\]\(([^)]+)\)", source))
        for term in ["FIPS 202/203", "SP 800-38D", "cloudflare.com", "example.com", "ASan+LSan+UBSan", "human cryptographic audit"]:
            require(term in source and term in contents, f"Missing disclosure text {term} in {path.name} or HTML")

    # Also verify local paths embedded in the JS stack pane exist on disk
    for rel in re.findall(r'(?:src|tests):"([^"]+)"', parser.scripts[1][1]):
        require((ROOT / rel).exists(), f"Missing JS stack link {rel}")

    local = 0
    for link in sorted(parser.links):
        url = urlsplit(link)
        if url.scheme:
            require(url.scheme == "https", f"Unexpected URL {link}")
            continue
        if url.path:
            target = HERE / url.path
            require(target.exists(), f"Missing local file {link}")
            if url.fragment and target.suffix == ".md":
                require("## " + url.fragment.replace("-", " ").capitalize() in target.read_text(),
                        "Unknown Markdown anchor " + link)
        elif url.fragment:
            require(url.fragment in parser.ids, f"Unknown anchor {link}")
        local += 1
    print(f"{local} unique local references and anchors resolved")

    # Verify KiCad 10 clean-sweep benchmark payload
    kicad = data["kicad"]
    require(len(kicad) == 4, "Expected 4 KiCad 10 benchmark groups")
    require(kicad[0]["rows"][0]["median_ms"] == 81.97 and kicad[0]["rows"][0]["rss_mb"] == 46.68,
            "Unexpected T3 DRC baseline")
    require(kicad[1]["rows"][0]["median_ms"] == 11.10, "Unexpected T4 ERC baseline")
    require(kicad[2]["rows"][0]["median_ms"] == 20.50, "Unexpected T2 Gerber baseline")
    require(kicad[3]["rows"][0]["median_ms"] == 14.98, "Unexpected T2 SVG baseline")
    print("4 KiCad 10 clean-sweep benchmark groups verified (81.97 ms T3 DRC, 11.10 ms T4 ERC, 46.68 MB RSS)")

    # Verify 5 live zero-LLVM targets
    for key, (expected_size, magic) in NATIVE_TARGETS.items():
        unit = data["native"][key]
        raw = base64.b64decode(unit["data"], validate=True)
        require(len(raw) == expected_size and raw.startswith(magic), f"Bad {key} capture")
        require(sha256(raw).hexdigest() == unit["sha256"], f"Bad {key} digest")
        cuts = unit["offsets"]
        require(cuts[0] == 0 and cuts[-1] == expected_size and sorted(set(cuts)) == cuts, f"Invalid {key} file map")

    # Verify 3 pure-Stone 0.2.0 division proof captures
    proof = data["proof"]
    require(proof["open"]["size"] == 892 and proof["open"]["guards"] == 9 and proof["open"]["guard_bytes"] == 44,
            "Unexpected open proof capture")
    require(proof["nonzero"]["size"] == 915 and proof["nonzero"]["guards"] == 6 and proof["nonzero"]["guard_bytes"] == 34,
            "Unexpected nonzero proof capture")
    require(proof["positive"]["size"] == 881 and proof["positive"]["guards"] == 0 and proof["positive"]["guard_bytes"] == 0,
            "Unexpected positive proof capture")
    require(proof["nonzero"]["size"] - proof["positive"]["size"] == 34, "Unexpected nonzero->positive delta")

    # Verify Lithophone manifest
    manifest = json.loads((ROOT / "opus/lithophone/out/capsule_manifest.json").read_text())
    require(list(manifest["checks"].values()) == [True] * 8, "Manifest flags changed")
    require((manifest["zstd_raw_bytes"], manifest["zstd_comp_bytes"]) == (648, 643), "Manifest size change")
    require((ROOT / "opus/lithophone/web/lithophone_kernel.wasm").stat().st_size == 26008, "Kernel size change")
    print("3 pure-Stone 0.2.0 proof cases, 5 zero-LLVM native binaries, and 8 Lithophone checks matched")


def check_posts():
    deck = (HERE / "LAUNCH_COPY_DECK.md").read_text()
    posts = re.findall(r"^```text\n([1-8]/8 .+)\n```$", deck, re.MULTILINE)
    require(len(posts) == 8, "Expected eight X posts")
    counts = []
    for i, post in enumerate(posts, 1):
        require(post.startswith(f"{i}/8 "), "Thread numbering")
        short = re.sub(r"https://\S+|\b(?:cloudflare|example)\.com\b", "x" * 23, post)
        n = max(len(post), len(short))
        require(n <= 280, f"Post {i} too long ({n})")
        counts.append(n)
    print("Eight X posts with conservative character counts", counts)


def check_cards():
    files = {p.name for p in (HERE / "assets").glob("*.png")}
    require(files == set(CARDS), "Unexpected launch-card file set")
    for name, size in CARDS.items():
        with Image.open(HERE / "assets" / name) as image:
            require(image.format == "PNG" and image.size == size and image.mode == "RGB", f"Invalid {name}")
            desc = image.info.get("Description", "")
            require(re.search(r"human cryptographic audit(?:\s+is)?\s+pending", desc) is not None,
                    f"Missing disclosure metadata in {name}")
            image.verify()
        print(name, size, "RGB PNG verified")


if __name__ == "__main__":
    check_page()
    check_posts()
    check_cards()
