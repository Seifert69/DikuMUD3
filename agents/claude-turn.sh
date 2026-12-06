#!/bin/bash
#
# Runs one claude turn for an agent, like `timeout <seconds> claude <args>`, and also ends it
# when it hangs: when for $CLAUDE_TURN_IDLE seconds (300) none of its commands runs (a Bash tool
# call: a mud.py read, a lokee-sonnet call) and its conversation (~/.claude/projects/<cwd>/)
# doesn't grow. A turn that sleeps inside itself can't hear the mud: on 2026-11-04 Lokee's
# watcher waited for its own wakeup for half an hour while a tell from Papi went unread.
#
# Only the tools an agent uses exist for it (--tools), so it has no way to wait but its own
# commands.
#
# With CLAUDE_TURN_GUARD=1 (the runners' own turns) it also tells bin/claude-login whether the
# Claude login worked, and adds to the prompt (the last argument) what players said while it
# didn't (missed.txt, from claude-login wait).
#
# Installed as ~/bin/claude-turn:  bin/claude-turn <seconds> -p "<prompt>" ...
#
max=$1
shift
IDLE=${CLAUDE_TURN_IDLE:-300}
TOOLS=${CLAUDE_TURN_TOOLS:-Bash,Read,Edit,Write,Grep,Glob}
dir=$HOME/.claude/projects/$(pwd | tr '/.' '--')
guard=${CLAUDE_TURN_GUARD:-}
unset CLAUDE_TURN_GUARD  # not for the turns its commands start (lokee-call)

if [ -n "$guard" ]; then
    missed=$HOME/.local/state/mud/$MUD_AGENT/missed.txt
    if [ -s "$missed" ]; then
        set -- "${@:1:$#-1}" "${!#}

$(cat "$missed")"
    fi
    out=$(mktemp)
    trap 'rm -f "$out"' EXIT
    claude --tools "$TOOLS" "$@" > "$out" 2>&1 &
    pid=$!
    tail -n +1 -f --pid=$pid "$out" &  # what it says goes on to the caller's log as it comes
else
    claude --tools "$TOOLS" "$@" &
    pid=$!
fi
start=$(date +%s)
last=$start
while kill -0 $pid 2>/dev/null; do
    sleep 10
    now=$(date +%s)
    if pgrep -P $pid -f shell-snapshots >/dev/null; then  # one of its commands is running
        last=$now
    fi
    grew=$(stat -c %Y "$dir"/*.jsonl 2>/dev/null | sort -n | tail -1)
    ((${grew:-0} > last)) && last=$grew
    if ((now - start >= max)); then
        echo "=== $(date '+%F %T') claude-turn: over ${max}s, stopped"
        kill $pid
        break
    elif ((now - last >= IDLE)); then
        echo "=== $(date '+%F %T') claude-turn: idle for ${IDLE}s (no command running, nothing said), stopped"
        kill $pid
        break
    fi
done
wait $pid
code=$?
if [ -n "$guard" ]; then
    wait  # for tail to pass on the last lines
    # (a refused turn ends in seconds; a turn that worked may quote the error in what it says)
    if (($(date +%s) - start < 120)) && bin/claude-login failed "$out"; then
        bin/claude-login count $start
    else
        bin/claude-login ok
        rm -f "$missed"  # (only now: a turn that failed gets it again next time)
    fi
fi
exit $code
