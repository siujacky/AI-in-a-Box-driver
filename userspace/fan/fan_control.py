"""Fan control for Rockchip RK3588.

Uses state machine to montor fan state and SoC temperature.  Intended for
background use in a boot script such as /etc/rc.local.
`taskset -c 0-3 python3 -u /<home_path>/speech_kit/ai_box/fan_control.py &`

See README installation for needed permissions.

Can be tested with `stress-ng`.
  sudo apt update
  sudo apt install stress-ng
  stress-ng -c 8  # Runs all 8 cores at 100%.
"""
import os
import time

import psutil

from fan_state_machine import StateMachine
from pwm_fan import set_pwm_fan_speed


def main():
  is_fan = True

  state_machine = StateMachine()

  try:
    while True:

      current_sensors_temperatures = psutil.sensors_temperatures()

      for entries in current_sensors_temperatures['soc_thermal']:

        if state_machine.update_state(is_fan=is_fan,
                                      soc_temp=entries.current):
          if state_machine.fan_on():
            set_pwm_fan_speed(4)
          else:
            set_pwm_fan_speed(0)

      time.sleep(0.5)

  except KeyboardInterrupt:
    print('\nCtrl+C detected, exiting with fan off.')
    set_pwm_fan_speed(0)


if __name__ == '__main__':
    main()
