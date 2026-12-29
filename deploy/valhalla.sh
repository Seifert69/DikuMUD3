#!/bin/bash
#
# Deploys to valhalla.com. Run from the repository root:
#
#   deploy/valhalla.sh client           check that https://valhalla.com/v3/ serves the web client production
#                                       got at its last deploy; lists the files that differ
#   deploy/valhalla.sh site             pull request that puts it there (see "The web client" below)
#   deploy/valhalla.sh test [resume]    test mud: compile master, reboot, check it runs
#                                       (resume: the button was pressed already, just watch)
#   deploy/valhalla.sh prod [resume]    production: adopt the test build, reboot when no mortals are on, check
#
# If Papi is logged in already they stop, unless TN_THROW=1 says to throw that copy out.
# test and prod log in as Papi over telnet. The password is read from ~/.config/valhalla/papi_pw
# (mode 600, outside the repository), or from $PAPI_PW when that is set.
# SSH needs the valhalla.com entry in ~/.ssh/config (user seifert).
#
#   test mud    /home/mud/vme   "Valhalla Test Mud"  telnet 4442  (has the build tree, compile.sh)
#   production  /home/val/vme   "Valhalla"           telnet 4242, websocket 4280  (adopt.sh -> toprod.sh)
#
# In both muds Papi's cottage (goto compiler) holds the compiler (press button / look screen:
# compile.log), the parallel universe (adopt universe / look symbols: adopt.log) and the
# reboot daemon (ruffle daemon: reboots as soon as no mortals are online, checked every 5 minutes).
#
# The web client: the test compile (totest.sh) copies vme/www/client, with the maps of vme/www/img in
# its img/, to /data/www/v3-test on the server; adopting it (toprod.sh) copies that to /data/www/v3.
# nginx doesn't serve those folders yet: https://valhalla.com/v3/ is public/v3 in
# blinksoft/valhalla-site. "site" opens the pull request that updates it from /data/www/v3; merging
# that deploys it. Zone maps go with the rooms' gmap positions in the zone files, so run and merge it
# after "prod" is done: until both are live, the marker is in the wrong place on a changed map.
#
set -euo pipefail

HOST=valhalla.com
SSH="ssh -o BatchMode=yes seifert@$HOST"
LIVE_CLIENT=/data/www/v3
SITE=blinksoft/valhalla-site
HERE=$(cd "$(dirname "$0")" && pwd)
TN="python3 -u $HERE/tn.py"

say() { echo; echo "=== $* ($(date +%H:%M:%S))"; }

PW_FILE=~/.config/valhalla/papi_pw
if [[ -z "${PAPI_PW:-}" && -s $PW_FILE ]]; then
    PAPI_PW=$(head -n1 "$PW_FILE")
fi

steps() { # writes a steps file for tn.py and prints its name
    local f
    f=$(mktemp --suffix=.json)
    echo "$1" > "$f"
    echo "$f"
}

# PID of the vme run by a unix user (mud = test, val = production)
vme_pid() { $SSH "pgrep -u $1 -x vme" 2>/dev/null | head -1; }

# Waits until the vme of user $1 is a new process (old PID $2) and port $3 answers a login.
wait_reboot() {
    local user=$1 old=$2 port=$3 max=$4 pid
    local end=$((SECONDS + max))
    while ((SECONDS < end)); do
        pid=$(vme_pid "$user" || true)
        if [[ -n "$pid" && "$pid" != "$old" ]]; then
            echo "vme restarted: PID $old -> $pid"
            sleep 20 # zones load before the mplexers connect
            return 0
        fi
        sleep 30
    done
    echo "vme of $user did not restart within $max s"
    return 1
}

check_login() { # port, extra commands
    local f
    f=$(steps "[{\"send\": \"look\"}, $2, {\"send\": \"quit\"}]")
    TN_PW=$PAPI_PW $TN $HOST "$1" papi "$f"
    rm -f "$f"
}

client() {
    local tmp f differ=()
    tmp=$(mktemp -d)
    # "|| echo" in prod turns set -e off in here, and an empty folder would differ in nothing
    if ! rsync -a "seifert@$HOST:$LIVE_CLIENT/" "$tmp/" || [[ ! -s $tmp/index.html ]]; then
        rm -rf "$tmp"
        say "client: can't copy $HOST:$LIVE_CLIENT, not checked"
        return 1
    fi
    while read -r f; do
        # ?check=: past any cache
        curl -fsS "https://$HOST/v3/$f?check=$RANDOM" 2>/dev/null | cmp -s - "$tmp/$f" || differ+=("$f")
    done < <(cd "$tmp" && find . -type f ! -name '*.md' -printf '%P\n' | sort)
    rm -rf "$tmp"
    if ((${#differ[@]} == 0)); then
        say "client: https://$HOST/v3/ serves production's web client"
    else
        say "client: https://$HOST/v3/ differs from production's web client in: ${differ[*]}"
        return 1
    fi
}

# In a clone of its own, so a checkout of valhalla-site is left alone
site() {
    local tmp branch title
    branch=game-client-$(date +%Y%m%d-%H%M)
    title="Update the game client in public/v3 to production's"
    tmp=$(mktemp -d)
    gh repo clone "$SITE" "$tmp" -- -q --depth 1
    rsync -a --delete "seifert@$HOST:$LIVE_CLIENT/" "$tmp/public/v3/"
    git -C "$tmp" add -A public/v3
    if git -C "$tmp" diff --cached --quiet; then
        say "site: $SITE has production's web client already"
    else
        git -C "$tmp" diff --cached --stat
        git -C "$tmp" checkout -q -b "$branch"
        git -C "$tmp" commit -q -m "$title"
        git -C "$tmp" push -q origin "$branch"
        (cd "$tmp" && gh pr create --head "$branch" --title "$title" \
            --body "The web client and zone maps of production's last deploy, copied by DikuMUD3's \`deploy/valhalla.sh site\`. Merging it deploys it.")
    fi
    rm -rf "$tmp"
}

# "look screen", not "look at screen": the compiler only answers to exactly that
test_mud() {
    : "${PAPI_PW:?put the Papi password in $PW_FILE}"
    local old f press='{"send": "press button", "after": 5},'
    [[ "${1:-}" == resume ]] && press=""
    old=$(vme_pid mud)
    say "test: compile master (test vme PID $old)"
    f=$(steps '[{"send": "goto compiler", "again": true}, '"$press"'
        {"poll": "look screen", "until": "\\*\\*\\* END compile", "fail": "ERROR running", "every": 60, "timeout": 5400},
        {"send": "ruffle daemon", "after": 5}, {"send": "quit"}]')
    TN_PW=$PAPI_PW $TN $HOST 4442 papi "$f"
    rm -f "$f"
    say "test: waiting for the reboot"
    wait_reboot mud "$old" 4442 1800
    say "test: login and wstat world"
    check_login 4442 '{"send": "wstat world", "after": 5}'
}

prod() {
    : "${PAPI_PW:?put the Papi password in $PW_FILE}"
    local old f adopt='{"send": "adopt universe", "after": 5},'
    [[ "${1:-}" == resume ]] && adopt=""
    old=$(vme_pid val)
    say "prod: adopt the universe (production vme PID $old)"
    f=$(steps '[{"send": "goto compiler", "again": true}, '"$adopt"'
        {"poll": "look symbols", "until": "\\*\\*\\* END adopt", "fail": "ERROR running", "every": 60, "timeout": 3600},
        {"send": "ruffle daemon", "after": 5}, {"send": "quit"}]')
    TN_PW=$PAPI_PW $TN $HOST 4242 papi "$f"
    rm -f "$f"
    say "prod: waiting for the reboot (when no mortals are online; may take hours)"
    wait_reboot val "$old" 4242 $((24 * 3600))
    say "prod: login"
    check_login 4242 '{"send": "wstat world", "after": 5}'
    client || echo "The web client doesn't come with the game: deploy/valhalla.sh site"
}

case "${1:-}" in
client) client ;;
site) site ;;
test) test_mud "${2:-}" ;;
prod) prod "${2:-}" ;;
*) sed -n '2,/^set /{/^#/p}' "$0"; exit 2 ;;
esac; exit # on esac's line: a run lasts hours, and bash would read on in a script edited meanwhile
