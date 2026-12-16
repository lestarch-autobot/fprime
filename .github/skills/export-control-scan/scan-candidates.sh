#!/usr/bin/env bash
# scan-candidates.sh — Steps 1 and 2 of .github/skills/export-control-scan/SKILL.md
#
# Usage: scan-candidates.sh <target> [terms-file] [out-dir]
#
# Writes:
#   <out>/01-inventory.txt    file counts, attention files, git metadata
#   <out>/02-candidates.tsv   class<TAB>file<TAB>line<TAB>matched-text<TAB>allow-hint
#   <out>/02-dismissed.tsv    rows auto-dismissed R4 by `boilerplate` terms
#   <out>/allow.txt           `allow` terms from the terms file (for Step 4, R2)
#
# Every hit is a CANDIDATE, not a finding. Step 3 (read pass) and
# Step 4 (classify) in the skill are still required. Requires GNU
# grep (`ggrep` on macOS: export GREP=ggrep).
set -u

GREP="${GREP:-grep}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TAB="$(printf '\t')"

TARGET="${1:?usage: scan-candidates.sh <target> [terms-file] [out-dir]}"
TERMS="${2:-}"
OUT="${3:-}"

TARGET="$(cd "$TARGET" 2>/dev/null && pwd)" || { echo "target not found: $1" >&2; exit 2; }
if [ -z "$TERMS" ]; then
    TERMS="$SCRIPT_DIR/terms.txt"
    TERMS_KIND="template"
else
    TERMS_KIND="$TERMS"
fi
[ -r "$TERMS" ] || { echo "terms file not readable: $TERMS" >&2; exit 2; }
TERMS="$(cd "$(dirname "$TERMS")" && pwd)/$(basename "$TERMS")"

# Validate the terms file before scanning: a mistyped kind or an invalid
# regex would otherwise drop a term silently.
bad=0; n=0
while IFS= read -r line || [ -n "$line" ]; do
    n=$((n + 1))
    case "$line" in ''|'#'*) continue ;; esac
    kind="${line%%[[:space:]]*}"; term="${line#*[[:space:]]}"
    term="${term#"${term%%[![:space:]]*}"}"
    if [ "$kind" = "$line" ] || [ -z "$term" ]; then
        echo "terms:$n: missing term after kind '$kind'" >&2; bad=1; continue
    fi
    case "$kind" in
        project|dataitem|hardware|docref|host|vendor|allow|boilerplate) ;;
        *) echo "terms:$n: unknown kind '$kind'" >&2; bad=1; continue ;;
    esac
    printf '' | "$GREP" -E -e "$term" >/dev/null 2>&1
    [ $? -le 1 ] || { echo "terms:$n: invalid regular expression: $term" >&2; bad=1; }
done < "$TERMS"
[ "$bad" -eq 0 ] || { echo "terms file rejected; nothing was scanned: $TERMS" >&2; exit 2; }

[ -n "$OUT" ] || OUT="$TARGET/.export-control-scan"
mkdir -p "$OUT" || exit 2
OUT="$(cd "$OUT" && pwd)"
# The artifacts quote the sensitive content they find: keep them out of git.
printf '*\n' > "$OUT/.gitignore"

INVENTORY="$OUT/01-inventory.txt"
CANDIDATES="$OUT/02-candidates.tsv"
DISMISSED="$OUT/02-dismissed.tsv"
ALLOW="$OUT/allow.txt"
BOILER="$OUT/.boilerplate"
RAW="$OUT/.candidates.raw"
FILES="$OUT/.files"
: > "$RAW"
: > "$ALLOW"
: > "$BOILER"

# All paths are relative to the target, so nothing outside it is recorded.
cd "$TARGET" || exit 2
OUT_REL=""
case "$OUT/" in "$TARGET"/*) OUT_REL="${OUT#"$TARGET"/}" ;; esac

# Exclusions shared by inventory and grep.
EXCL=(--exclude-dir=.git --exclude-dir='build-*' --exclude-dir='*venv*'
      --exclude-dir=node_modules --exclude-dir=__pycache__)
[ -z "$OUT_REL" ] || EXCL+=(--exclude-dir="$(basename "$OUT")")

# ---------------------------------------------------------------- Step 1
find . \( -name .git -o -name 'build-*' -o -name '*venv*' -o -name node_modules \
          -o -name __pycache__ \) -prune -o -type f -print |
    sed 's#^\./##' |
    P="$OUT_REL" awk '{ p = ENVIRON["P"]; if (p == "" || index($0, p "/") != 1) print }' |
    LC_ALL=C sort > "$FILES"
{
    echo "# export-control-scan inventory"
    echo "target: $TARGET"
    echo "terms: $TERMS_KIND"
    if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
        echo "commit: $(git rev-parse -q --verify HEAD 2>/dev/null || echo n/a)"
        remote="$(git remote get-url origin 2>/dev/null || echo n/a)"
        remote="$(printf '%s' "$remote" | sed -E 's#//[^/@]*@#//#')"   # never record credentials
        echo "remote: $remote"
        case "$remote" in
            *github.jpl*|*jpl.nasa.gov*) echo "remote_public: no" ;;
            *github.com*|*gitlab.com*)   echo "remote_public: yes" ;;
            *)                           echo "remote_public: unknown" ;;
        esac
    else
        echo "commit: n/a"; echo "remote: n/a"; echo "remote_public: unknown"
    fi
    echo
    echo "## files"
    echo "total: $(wc -l < "$FILES" | tr -d ' ')"
    echo
    echo "## by extension"
    sed -n 's/.*\.\([A-Za-z0-9]\{1,8\}\)$/\1/p' "$FILES" | LC_ALL=C sort | uniq -c | sort -rn
    echo
    echo "## attention files (read in full in Step 3)"
    "$GREP" -E '(^|/)(README[^/]*|[^/]*\.(md|fpp|xml|json|ya?ml|ini|cfg|toml|csv|txt|hpp|h)|[^/]*(ICD|icd|Interface|Config|Table|Calib|Params|Limits)[^/]*)$|(^|/)docs/' "$FILES" |
        "$GREP" -viE '\.(svg|png|jpe?g|gif|bmp|pdf|drawio|xlsx?|docx?|pptx?|wasm|wat|bin|o|a|so)$'
} > "$INVENTORY"

# ---------------------------------------------------------------- Step 2
# emit <class> <pattern> [flags]  -> appends TSV rows to RAW
emit() {
    local class="$1" pattern="$2" flags="${3:-}"
    # --null separates the file name from `line:text`, so names holding `:` parse.
    # shellcheck disable=SC2086
    "$GREP" -rnIE --null $flags "${EXCL[@]}" -e "$pattern" . 2>/dev/null | tr '\0' '\t' |
        awk -v cls="$class" '
            {
                i = index($0, "\t"); f = substr($0, 1, i - 1); rest = substr($0, i + 1)
                j = index(rest, ":"); l = substr(rest, 1, j - 1); t = substr(rest, j + 1)
                sub(/^\.\//, "", f); gsub(/[\t\r]/, " ", t)
                if (length(t) > 160) t = substr(t, 1, 160) "..."
                printf "%s\t%s\t%s\t%s\n", cls, f, l, t
            }' >> "$RAW"
}
# emit_path <class> <pattern> [flags] -> a term that matches a file PATH (line 0)
emit_path() {
    local class="$1" pattern="$2" flags="${3:-}"
    # shellcheck disable=SC2086
    "$GREP" -E $flags -e "$pattern" "$FILES" 2>/dev/null |
        awk -v cls="$class" '{ printf "%s\t%s\t0\tpath: %s\n", cls, $0, $0 }' >> "$RAW"
}

# EC-1 explicit markings
emit EC-1 '\b(ITAR|USML|ECCN|EAR99|9[ADE]515|CUI//|CUI\b|SP-EXPT|SP-CTI|PROPIN|SBU\b|FOUO|NOFORN|Export[- ]Controlled|Distribution Statement|Technical Data)\b'

# EC-3 / EC-4 domain vocabulary (expect many R1 dismissals). Phrases are
# case-insensitive; acronyms are case-sensitive to keep `sel`, `tid`, `imu` out.
emit EC-3 '\b(interface control document|flight rule|link budget|orbit (insertion|determination)|trajectory|ephemeris|delta[- ]?v|thruster|propellant|attitude (control|determination)|star tracker|reaction wheel|gyro|sun sensor|fault protection|safe mode|safing|ranging|uplink rate|downlink rate|bit rate|carrier frequency|(X|S|Ka)-band|encrypt|decrypt|cipher|key (schedule|exchange|wrap)|rad[- ]?hard|latch-?up)' -i
emit EC-3 '\b(ICD|FR-[0-9]+|IMU|AES|HMAC|SEU|SEL|TID)\b'

# EC-5 hardware part-number shapes
emit EC-5 '\b(RTG4|RT ?PolarFire|Virtex-?5QV|RAD750|GR7[0-9]{2}|LEON[0-9]|UT7[0-9]{2}|SmartFusion|Kintex|ProASIC|RH[0-9]{2,}|5962-[0-9]{5,})\b'

# EC-6 internal references
emit EC-6 '\bD-[0-9]{5,6}\b|jpl\.nasa\.gov|github\.jpl|jira\.jpl|wiki\.jpl|confluence|sharepoint|\\\\[A-Za-z0-9_.-]+\\|/(proj|projects|home)/[A-Za-z0-9_.-]+/|\b(JIRA|ECR|PFR|ISA|WR)[- ]?[0-9]{3,}\b'

# EC-7 proprietary markings
emit EC-7 '\b(proprietary|confidential|non-?disclosure|NDA|do not (distribute|redistribute)|internal use only|not for (public )?release|company (confidential|private)|all rights reserved)\b' -i

# EC-8 PII
emit EC-8 '[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}|\(?\b[0-9]{3}\)?[-. ][0-9]{3}[-. ][0-9]{4}\b|\b(badge|employee|emp)[ _-]?(id|no|number)\b' -i

# EC-9 credentials
emit EC-9 '(password|passwd|pwd|secret|token|api[_-]?key|private[_-]?key|client[_-]?secret)[[:space:]]*[:=][[:space:]]*["'"'"'][^"'"'"']{6,}|-----BEGIN [A-Z ]*PRIVATE KEY-----|\bAKIA[0-9A-Z]{16}\b|\bgh[pousr]_[A-Za-z0-9]{30,}\b|\bxox[baprs]-[A-Za-z0-9-]{10,}\b' -i

# Terms file: `<kind> <regex>` per line (validated above). Project terms are
# matched against file contents and file paths.
while IFS= read -r line || [ -n "$line" ]; do
    case "$line" in ''|'#'*) continue ;; esac
    kind="${line%%[[:space:]]*}"; term="${line#*[[:space:]]}"
    term="${term#"${term%%[![:space:]]*}"}"   # trim leading whitespace
    case "$kind" in
        project)  emit EC-2 "$term" -i; emit_path EC-2 "$term" -i ;;
        dataitem) emit EC-3 "$term" -i; emit_path EC-3 "$term" -i ;;
        hardware) emit EC-5 "$term" -i; emit_path EC-5 "$term" -i ;;
        docref)   emit EC-6 "$term";    emit_path EC-6 "$term" ;;
        host)     emit EC-6 "$term" -i ;;
        vendor)   emit EC-7 "$term" -i; emit_path EC-7 "$term" -i ;;
        allow)    printf '%s\n' "$term" >> "$ALLOW" ;;
        boilerplate) printf '%s\n' "$term" >> "$BOILER" ;;
    esac
done < "$TERMS"

# De-duplicate, order by file / line / class, then mark each row with the first
# `boilerplate` and the first `allow` term that matches its text. One grep per
# term, not per row. Boilerplate auto-dismisses EC-7 rows only: a marking,
# credential, or project name on a license line stays a candidate.
LC_ALL=C sort -u "$RAW" | LC_ALL=C sort -s -t "$TAB" -k2,2 -k3,3n -k1,1 > "$RAW.sorted"
cut -f4- "$RAW.sorted" > "$RAW.text"
: > "$RAW.marks"
mark() {   # mark <B|A> <terms-file>
    local b
    while IFS= read -r b; do
        [ -n "$b" ] || continue
        "$GREP" -niE -e "$b" "$RAW.text" 2>/dev/null | cut -d: -f1 |
            K="$1" T="$b" awk '{ printf "%s\t%s\t%s\n", $0, ENVIRON["K"], ENVIRON["T"] }' >> "$RAW.marks"
    done < "$2"
}
mark B "$BOILER"
mark A "$ALLOW"
: > "$RAW.keep"; : > "$RAW.drop"
awk -F'\t' -v keep="$RAW.keep" -v drop="$RAW.drop" '
    NR == FNR { k = $1 SUBSEP $2; if (!(k in m)) m[k] = $3; next }
    {
        t = $4; for (i = 5; i <= NF; i++) t = t " " $i
        if ($1 == "EC-7" && ((FNR SUBSEP "B") in m)) {
            printf "-\tdismissed\tR4\t%s\t%s\t%s\tboilerplate: %s\n", $2, $3, t, m[FNR SUBSEP "B"] >> drop
            next
        }
        printf "%s\t%s\t%s\t%s\t%s\n", $1, $2, $3, t, m[FNR SUBSEP "A"] >> keep
    }' "$RAW.marks" "$RAW.sorted"

{
    echo "# export-control-scan candidates (Step 2). Every row is a CANDIDATE; classify or dismiss each in Step 4."
    echo "# target: $TARGET"
    echo "# terms: $TERMS_KIND"
    echo "# allow-hint: non-empty means an allow term matched this line; dismiss R2 only if the allow term is what triggered the hit."
    printf '# counts:'
    for c in EC-1 EC-2 EC-3 EC-5 EC-6 EC-7 EC-8 EC-9; do
        printf ' %s=%s' "$c" "$(awk -F'\t' -v c="$c" '$1==c' "$RAW.keep" | wc -l | tr -d ' ')"
    done
    echo
    printf 'class\tfile\tline\tmatched-text\tallow-hint\n'
    cat "$RAW.keep"
} > "$CANDIDATES"
{
    echo "# export-control-scan auto-dismissed rows (boilerplate terms). Copy into 04-findings.tsv unchanged."
    printf 'id\toutcome\treason\tfile\tline\tanchor\twhy\n'
    cat "$RAW.drop"
} > "$DISMISSED"

echo "inventory:  $INVENTORY"
echo "candidates: $CANDIDATES ($(wc -l < "$RAW.keep" | tr -d ' ') rows)"
echo "dismissed:  $DISMISSED ($(wc -l < "$RAW.drop" | tr -d ' ') rows, R4 boilerplate)"
echo "allow:      $ALLOW ($(wc -l < "$ALLOW" | tr -d ' ') terms)"
rm -f "$RAW" "$RAW.sorted" "$RAW.text" "$RAW.marks" "$RAW.keep" "$RAW.drop" "$BOILER" "$FILES"
[ "$TERMS_KIND" = "template" ] && echo "NOTE: template terms file used; report must carry 'terms: template' and risk level Unknown (SKILL.md §5b)."
exit 0
