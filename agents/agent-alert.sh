#!/bin/bash
#
# Tells the people who run the agents that something needs them: bin/agent-alert "<message>".
# claude-login calls it when an agent's Claude login keeps failing, and when it works again.
# For now it only keeps the message in ~/.local/state/mud/alerts.log; a chat message comes later.
#
# Installed as ~/bin/agent-alert.
#
mkdir -p -m 700 "$HOME/.local/state/mud"
echo "$(date '+%F %T') $*" >> "$HOME/.local/state/mud/alerts.log"
