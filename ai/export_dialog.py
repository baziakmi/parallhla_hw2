#!/usr/bin/env python3
"""export_dialog.py -- keep ONE conversation from a Claude data export, as Markdown.

    python3 ai/export_dialog.py ~/Downloads/conversations-000.zip            (lists the best matches)
    python3 ai/export_dialog.py ~/Downloads/conversations-000.zip --pick 1 -o ai/claude-dialog.md

The export (Settings > Privacy > Export data) holds ALL your conversations.
This script searches them for a keyword (default: "all-kNN" and "knn") and
writes only the chosen one, every prompt and every answer, in order.
Uploaded files are not in the export: keep them in ai/files/.
Standard library only.  The export format is read loosely (several field
names are tried), since it can change.
"""
import argparse, json, os, sys, zipfile


def _collect(obj, out):
    """Add every conversation found in a parsed JSON value to out."""
    if isinstance(obj, list):
        for x in obj:
            _collect(x, out)
    elif isinstance(obj, dict):
        if isinstance(obj.get("chat_messages"), list) or isinstance(obj.get("messages"), list):
            out.append(obj)
        elif isinstance(obj.get("conversations"), list):
            _collect(obj["conversations"], out)


def _parse(raw, name, out):
    try:
        _collect(json.loads(raw), out)
    except ValueError:                      # maybe JSON Lines
        for line in raw.decode("utf-8", "replace").splitlines():
            line = line.strip()
            if line:
                try:
                    _collect(json.loads(line), out)
                except ValueError:
                    pass


def load(paths):
    """Conversations from .zip files (any .json/.jsonl inside), .json files,
    or folders of them: the export comes as one or several files."""
    out = []
    for path in paths:
        if os.path.isdir(path):
            for root, _, files in os.walk(path):
                for f in files:
                    if f.endswith((".json", ".jsonl")):
                        with open(os.path.join(root, f), "rb") as fh:
                            _parse(fh.read(), f, out)
        elif path.endswith(".zip"):
            with zipfile.ZipFile(path) as z:
                for name in z.namelist():
                    if name.endswith((".json", ".jsonl")):
                        _parse(z.read(name), name, out)
        else:
            with open(path, "rb") as fh:
                _parse(fh.read(), path, out)
    if not out:
        sys.exit("no conversations found in %s" % ", ".join(paths))
    return out


def messages(conv):
    for key in ("chat_messages", "messages"):
        if isinstance(conv.get(key), list):
            return conv[key]
    return []


def text_of(msg):
    parts = []
    content = msg.get("content")
    if isinstance(content, list):
        for c in content:
            if isinstance(c, dict):
                if c.get("type") == "text" and c.get("text"):
                    parts.append(c["text"])
                elif c.get("type") == "tool_use":
                    parts.append("[tool call: %s]" % c.get("name", "?"))
    if not parts and isinstance(msg.get("text"), str):
        parts.append(msg["text"])
    for a in msg.get("attachments") or []:
        if isinstance(a, dict):
            parts.append("[attached: %s]" % (a.get("file_name") or a.get("name") or "file"))
    for f in msg.get("files") or []:
        if isinstance(f, dict):
            parts.append("[file: %s]" % (f.get("file_name") or f.get("name") or "file"))
    return "\n\n".join(parts).strip()


def who(msg):
    s = (msg.get("sender") or msg.get("role") or "").lower()
    return "Me" if s in ("human", "user") else "Claude"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("export", nargs="+",
                    help="the export: conversations-000.zip (or any .zip/.json/folder of it)")
    ap.add_argument("--keyword", action="append",
                    help="text to look for (repeatable; default: all-kNN, knn)")
    ap.add_argument("--pick", type=int, help="which match to write (1 = best)")
    ap.add_argument("-o", "--out", default="ai/claude-dialog.md")
    a = ap.parse_args()
    keys = [k.lower() for k in (a.keyword or ["all-kNN", "knn"])]

    convs = load(a.export)
    scored = []
    for c in convs:
        ms = messages(c)
        body = "\n".join(text_of(m) for m in ms).lower()
        score = sum(body.count(k) for k in keys)
        if score:
            scored.append((score, c, ms))
    scored.sort(key=lambda x: -x[0])
    if not scored:
        sys.exit("no conversation mentions %s" % keys)

    if a.pick is None:
        print("Conversations that mention %s (best first):" % keys)
        for i, (score, c, ms) in enumerate(scored[:8], 1):
            print("  %d. %-50s  %s  %4d messages  (%d matches)" % (
                i, (c.get("name") or "(no title)")[:50], (c.get("created_at") or "")[:10],
                len(ms), score))
        print("\nThen:  python3 %s %s --pick N -o %s" % (sys.argv[0], " ".join(a.export), a.out))
        return

    score, c, ms = scored[a.pick - 1]
    with open(a.out, "w", encoding="utf-8") as f:
        f.write("# Dialog with Claude: %s\n\n" % (c.get("name") or "(no title)"))
        f.write("Started %s. Exported from claude.ai (Settings > Privacy > Export data), "
                "every message in order. Uploaded files are in ai/files/.\n\n"
                % (c.get("created_at") or "?")[:19].replace("T", " "))
        for m in ms:
            t = text_of(m)
            if not t:
                continue
            when = (m.get("created_at") or "")[:16].replace("T", " ")
            f.write("---\n\n## %s  %s\n\n%s\n\n" % (who(m), when, t))
    print("wrote %s: %d messages" % (a.out, len(ms)))


if __name__ == "__main__":
    main()
