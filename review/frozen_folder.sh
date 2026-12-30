#!/usr/bin/env bash
# Writes the path of a folder of another computer that stops answering for five seconds: frozen_folder.sh <typing>
set -euo pipefail
typing=$1
export QT_QPA_PLATFORM=offscreen
mkdir -p "$HOME/share/my photos" "$HOME/nas"
if ! mountpoint --quiet "$HOME/nas"; then
    mkdir -p "$HOME/.ssh" && chmod 700 "$HOME/.ssh"
    test -f "$HOME/.ssh/review" || ssh-keygen -q -t ed25519 -N '' -f "$HOME/.ssh/review"
    ssh-keygen -q -t ed25519 -N '' -f "$RUNNER_TEMP/host"
    /usr/sbin/sshd -f /dev/null -p 2222 -h "$RUNNER_TEMP/host" -o "AuthorizedKeysFile=$HOME/.ssh/review.pub" \
        -o StrictModes=no -o ListenAddress=127.0.0.1 -o "PidFile=$RUNNER_TEMP/sshd.pid" -o 'Subsystem=sftp internal-sftp'
    sshfs -p 2222 -o "StrictHostKeyChecking=no,UserKnownHostsFile=/dev/null,IdentityFile=$HOME/.ssh/review" \
        "$USER@127.0.0.1:$HOME/share" "$HOME/nas"
fi
ls "$HOME/nas"
echo '--- it answers'
"$typing" "$HOME/nas/my photos"
echo '--- it does not answer for five seconds'
connection=$(pgrep --exact ssh)
kill -STOP "$connection"
(sleep 5; kill -CONT "$connection") &
"$typing" "$HOME/nas/my photos"
wait
echo '--- what it asks the disk while it is written'
strace -f -e trace=file -o "$RUNNER_TEMP/trace.txt" "$typing" '/srv/my old photos' > /dev/null
grep '/srv' "$RUNNER_TEMP/trace.txt" | grep -v execve || echo 'nothing'
