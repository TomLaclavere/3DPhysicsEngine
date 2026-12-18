#!/usr/bin/env bash
set -euo pipefail

# =====================================================================
# Help message
# =====================================================================
usage() {
    cat <<'EOF'
Usage: ./scripts/refresh_notebooks.sh [options]

Clears notebooks that `git status` lists as modified only because they were run. The nbstripout
filter strips outputs and kernel metadata, so such a notebook has no diff, but its size changed and
git does not re-check it through the filter. `git add` on a notebook with no diff stages nothing:
it only updates the index, so `git status` stops listing it. Outputs stay in the files on disk.

Notebooks with a real diff (code or markdown changed) are left untouched and listed.

Options:
  -h, --help    Show this help message
EOF
}

# =====================================================================
# Parse arguments
# =====================================================================
while [[ $# -gt 0 ]]; do
    case "$1" in
        -h|--help) usage; exit 0;;
        *) echo "Unknown argument: $1"; usage; exit 1;;
    esac
done

cd "$(git rev-parse --show-toplevel)"

# =====================================================================
# Refresh notebooks listed as modified but without a diff
# =====================================================================
refreshed=0
changed=()
while IFS= read -r -d '' notebook; do
    if git diff --quiet -- "$notebook"; then
        git add -- "$notebook"
        refreshed=$((refreshed + 1))
    else
        changed+=("$notebook")
    fi
done < <(git ls-files -z --modified -- '*.ipynb')

echo "Refreshed $refreshed notebook(s) with no diff."
if [[ ${#changed[@]} -gt 0 ]]; then
    echo "Notebook(s) with real changes, left untouched:"
    printf '  %s\n' "${changed[@]}"
fi
