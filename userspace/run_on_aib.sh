#!/usr/bin/bash -xe
# Courtesy of https://stackoverflow.com/questions/59895/how-do-i-get-the-directory-where-a-bash-script-is-located-from-within-the-script
SCRIPT_DIR=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )

# Run as superuser enables booting from root and access to /sys/class/gpio.

sudo pulseaudio --start

sudo "${SCRIPT_DIR}"/configure_devices.sh

sudo taskset -c 4-7 python3 "${SCRIPT_DIR}"/main.py --microphone=default --buffer_duration=5 --gui --verbose "$@"
