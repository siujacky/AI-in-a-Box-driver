#!/bin/bash
# USB Audio Device support is experimental on AI in a Box.
# Find the first USB device (if they exist).
USB_SOURCE_STR=$(pactl list short sources | grep -i -m 1 "alsa_input.usb" | awk '{print $2}')

if [ -n "$USB_SOURCE_STR" ]; then
   echo "Found USB source:  $USB_SOURCE_STR"
   pactl set-default-source "$USB_SOURCE_STR"
else
   echo "Did not find external USB source - will use default AI Box source."
fi

# Get default source name string and index number.  Set volume for uctronics.
DEFAULT_SOURCE=$(pactl get-default-source)

if [[ $DEFAULT_SOURCE == *"alsa_input.platform-uctronics-sound"* ]]; then
  pactl set-source-volume @DEFAULT_SOURCE@ 0xFFFF
elif [[ $DEFAULT_SOURCE == *"alsa_input.usb-Nuvoton_UAC_1.0_Microphone"* ]]; then
  # The Movo USB-M1 lapel mic is more sensitive.
  pactl set-source-volume @DEFAULT_SOURCE@ 50%
elif [[ $DEFAULT_SOURCE == *"alsa_input.usb-Apple__Inc._EarPods"* ]]; then
  # Apple EarPods with wired USB-C connector.
  pactl set-source-volume @DEFAULT_SOURCE@ 89%
else
  # Set device volume to 100%.  This is suitable for Jounivo JV-610 stand mic.
  pactl set-source-volume @DEFAULT_SOURCE@ 100%
fi
DEFAULT_SOURCE_VOLUME=$(pactl get-source-volume @DEFAULT_SOURCE@ | grep "Volume: ")

echo "Default Source: $DEFAULT_SOURCE"
echo "$DEFAULT_SOURCE_VOLUME"
