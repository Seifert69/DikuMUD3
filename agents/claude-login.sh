#!/bin/bash
#
# The agents' Claude login: Dwili, Groa and Lokee share one account and one ~/.claude. From
# 2026-11-26 to 12-06 its login had expired. Every turn failed at once with "Failed to
# authenticate" while the characters stayed in the game: players were ignored for ten days,
# Dwili starved to death, and the coach's reviews were lost.
#
#   claude-login failed <file>   true when claude's output in <file> is the login error
#   claude-login count [start]   a turn or review that failed so (start: when that turn began):
#                                after DOWN_AFTER in a row the login is down
#                                (~/.local/state/mud/login-down), and bin/agent-alert says so
#   claude-login ok              a turn that worked: the count starts again
#   claude-login down            true while the login is down
#   claude-login wait            for the runners, at the top of their loop: while the login is
#                                down, log the character off and wait. One of the waiting agents
#                                tries it every RETRY seconds. Afterwards, what players said to
#                                this agent meanwhile (mud.py keeps it in memory/people/) goes in
#                                missed.txt, which claude-turn adds to its next turn's prompt.
#                                Exits 3 when the runner is to stop (~/.<agent>-stop).
#
# Installed as ~/bin/claude-login; run it from the agent's directory, with MUD_AGENT set.
#
STATE=$HOME/.local/state/mud
DOWN=$STATE/login-down    # since when the turns fail (epoch); its time stamp is the last try
FAILS=$STATE/login-fails  # "<failed turns in a row> <since when>"
DOWN_AFTER=3
RETRY=${CLAUDE_LOGIN_RETRY:-900}
AUTHFAIL='Failed to authenticate|OAuth session expired|Invalid API key'

case $1 in
failed)  # the error is all a refused call says: a line or two, not a reply that quotes it
    (($(wc -l < "$2") <= 5)) && grep -qE "$AUTHFAIL" "$2"
    ;;
down)
    [ -e "$DOWN" ]
    ;;
ok)
    rm -f "$FAILS"
    ;;
count)
    exec 9> "$STATE/login.lock"  # three runners and the reviews may count at once
    flock 9
    read -r n since 2>/dev/null < "$FAILS"
    n=$((${n:-0} + 1))
    # (from a few minutes before the first failed turn began: the question that woke it)
    since=${since:-$((${2:-$(date +%s)} - 300))}
    echo "$n $since" > "$FAILS"
    if ((n >= DOWN_AFTER)) && [ ! -e "$DOWN" ]; then
        echo "$since" > "$DOWN"
        bin/agent-alert "The agents' Claude login has failed $n times in a row ($MUD_AGENT). The" \
            "characters log off until it works again; it is tried every $((RETRY / 60)) minutes."
    fi
    ;;
wait)
    read -r since 2>/dev/null < "$DOWN" || exit 0
    echo "=== $(date '+%F %T') claude-login: the Claude login is down; $MUD_AGENT logs off and waits"
    bin/mud.py stop > /dev/null 2>&1
    while [ -e "$DOWN" ]; do
        [ -e "$HOME/.$MUD_AGENT-stop" ] && exit 3
        tried=$(stat -c %Y "$DOWN" 2>/dev/null) || break
        if (($(date +%s) - tried >= RETRY)); then
            touch "$DOWN"  # this agent tries; the others wait for it
            # (elsewhere, and kept nowhere: Dwili's next turn goes on with his own conversation)
            if answer=$(cd "$STATE" && timeout 120 claude -p --no-session-persistence --tools "" \
                        --model claude-haiku-5-5 "Answer with the one word ok." 2>&1) &&
               grep -qiw ok <<< "$answer"; then
                rm -f "$DOWN" "$FAILS"
                bin/agent-alert "The agents' Claude login works again; the characters log in."
                break
            fi
        fi
        sleep $((RETRY < 60 ? RETRY : 60))
    done
    echo "=== $(date '+%F %T') claude-login: the login works again; $MUD_AGENT logs in"
    # memory/people/<name>.txt: "2026-12-06 08:48 tell  Gurgi: hi", the agent's own lines too
    said=$(cat memory/people/*.txt 2>/dev/null |
           awk -v from="$(date -d @"$since" '+%Y-%m-%d %H:%M')" -v me="${MUD_AGENT^}:" \
               '$1 " " $2 >= from && $3 ~ /^(tell|say|ask|whisper)$/ && $4 != me' | sort | tail -60)
    if [ -n "$said" ]; then
        cat >> "$STATE/$MUD_AGENT/missed.txt" << EOF
While you were away (the Claude login failed from $(date -d @"$since" '+%F %H:%M') until $(date '+%F %H:%M'), and you were logged off for part of it), players said this and got no answer from you:

$said

Answer, by tell, those who are online now and asked you something.
EOF
    fi
    ;;
*)
    sed -n '/^#   /s/^#   //p' "$0"
    exit 2
    ;;
esac
