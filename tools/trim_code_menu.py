"""Takes the text menu out of the CodeMenu.asm that QuickLava's builder writes.

    python trim_code_menu.py CodeMenu.asm [Net-CodeMenu.asm ...]

Removes "Print Code Menu" and "Control Code Menu", which the plugin replaces, and leaves every other code alone.
Run it again after you rebuild your menu, then rebuild your GCT.
"""
import re
import sys

REMOVED = (b"Print Code Menu", b"Control Code Menu")


def trim(data):
    # Every code starts with its name and then a row of #'s.
    starts = [m.start() for m in re.finditer(rb"^[^\r\n#]*\[CM: [^\r\n]*\r?\n#+\r?\n", data, re.M)]
    bounds = starts + [len(data)]
    out = data[:bounds[0]]
    removed = []
    for start, end in zip(bounds, bounds[1:]):
        name = data[start:data.index(b"\n", start)].strip()
        if name.endswith(REMOVED):
            removed.append(name.decode())
        else:
            out += data[start:end]
    return out, removed


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for path in sys.argv[1:]:
        with open(path, "rb") as f:
            data = f.read()
        out, removed = trim(data)
        if removed:
            with open(path, "wb") as f:
                f.write(out)
        print("%s: %s" % (path, "removed " + ", ".join(removed) if removed else "nothing to remove"))


if __name__ == "__main__":
    main()
