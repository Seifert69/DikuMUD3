#!/bin/bash
#
# Tells Papi that something needs him: bin/agent-alert "<message>". claude-login calls it when
# the agents' Claude login keeps failing, and when it works again.
#
# It keeps the message in ~/.local/state/mud/alerts.log and sends it to Papi as a direct
# message on Discord, through the game: mud.py alert types `agentalert <text>` (comm.zon), which
# the mud's dispatcher passes to its Discord bot (the user in discord.dmuser). mud.py needs no
# Claude, so this works while the login is down; a character that is logged off logs in for
# it, and off again.
#
# Installed as ~/bin/agent-alert; run it from the agent's directory.
#
mkdir -p -m 700 "$HOME/.local/state/mud"
echo "$(date '+%F %T') $*" >> "$HOME/.local/state/mud/alerts.log"
msg=${*//$'\n'/ }  # one line: a command
if bin/mud.py status > /dev/null 2>&1; then
    bin/mud.py alert "$msg" > /dev/null 2>&1
elif bin/mud.py start > /dev/null 2>&1; then
    bin/mud.py alert "$msg" > /dev/null 2>&1
    bin/mud.py stop > /dev/null 2>&1
fi
