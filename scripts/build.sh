#!/data/data/com.termux/files/usr/bin/bash
# Usage: build "commit message"  -> push, wait for cloud APK, put it into the repo
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."

command -v gh >/dev/null || { echo "Run: pkg install gh"; exit 1; }
gh auth status >/dev/null 2>&1 || { echo "Run: gh auth login"; exit 1; }

git add -u
git add .gitignore main.cpp src shaders scripts android CMakeLists.txt .github
if ! git diff --cached --quiet; then
    [ -n "${1:-}" ] || { echo 'There are changes. Use: build "message"'; exit 1; }
    git commit -m "$1"
fi
git pull --rebase
git push

sha=$(git rev-parse HEAD)
echo "Waiting for GitHub Actions..."
id=""
for _ in $(seq 30); do
    id=$(gh run list --workflow android.yml --commit "$sha" --json databaseId -q '.[0].databaseId // empty')
    [ -n "$id" ] && break
    sleep 3
done
[ -n "$id" ] || { echo "Build did not start, check the Actions page"; exit 1; }

gh run watch "$id" --exit-status || { gh run view "$id" --log-failed | tail -40; exit 1; }

gh release download latest -p app-debug.apk -O app-debug.apk --clobber

if [ -d "$HOME/storage/downloads" ]; then
    cp -f app-debug.apk "$HOME/storage/downloads/universal-engine.apk"
    echo "APK: Downloads/universal-engine.apk"
fi
echo "Done."
