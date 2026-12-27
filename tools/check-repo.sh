#!/bin/bash
# Checks the files tracked by git before sharing them: no secrets, home addresses,
# vendor files or syntax errors. Reads only, runs nothing it finds. Usage: tools/check-repo.sh
cd "$(git rev-parse --show-toplevel)" || exit 2
bad=0; fail() { echo "FAIL: $1"; [ -n "$2" ] && echo "$2"; bad=1; }
search() { git grep -noIE "$1" -- . ':!tools/check-repo.sh' | cut -c1-160; }

r=$(search 'BEGIN [A-Z ]*PRIVATE KEY|(ssh-(ed25519|rsa)|ecdsa-sha2-[a-z0-9-]+) AAAA|gh[pousr]_[A-Za-z0-9]{30,}'); [ -n "$r" ] && fail "keys or tokens" "$r"
r=$(search 'psk="[^"]+"|psk=[0-9a-f]{64}'); [ -n "$r" ] && fail "Wi-Fi password" "$r"
r=$(search '(^|[^0-9.])(192\.168|172\.(1[6-9]|2[0-9]|3[01])|10\.[0-9]+)\.[0-9]+\.[0-9]+' | grep -vE '10\.55\.0\.[0-3]([^0-9]|$)|192\.168\.x'); [ -n "$r" ] && fail "private network address" "$r"
r=$(search '/home/[a-z]'); [ -n "$r" ] && fail "personal folder" "$r"
r=$(git ls-files | grep -E '(^|/)(pannello\.h|pi\.sh|wpa\.conf|known_hosts|authorized_keys|id_[a-z0-9]+)$|\.(img|bin|ko|dtb|fw|apk|pem|key|itb)$'); [ -n "$r" ] && fail "file that must stay out" "$r"
r=$(git ls-files -z | xargs -0 grep -LI '' 2>/dev/null | while read -r f; do [ -s "$f" ] && echo "$f"; done); [ -n "$r" ] && fail "binary file (images need an exception here)" "$r"

while IFS= read -r f; do
  case "$(head -c 40 "$f" | tr -d '\0' | head -n 1)" in
    '#!'*sh*) bash -n "$f" || fail "shell syntax: $f" ;;
  esac
  case "$f" in
    *.py) python3 -I -c 'import ast,sys; ast.parse(open(sys.argv[1]).read())' "$f" || fail "Python syntax: $f" ;;
  esac
done < <(git ls-files)
[ $bad = 0 ] && echo "OK: $(git ls-files | wc -l) files checked"
exit $bad
