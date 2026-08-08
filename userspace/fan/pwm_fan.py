"""Interface for using the Rock 5A pwm-fan connector.

See Radxa webpage.
https://docs.radxa.com/en/rock5/rock5a/accessories-guides/heatsink-2513

Requires permissions for the folder. e.g.: given the pwm-fan is device `0`.
sudo chmod 777 /sys/class/thermal/cooling_device0/cur_state
"""
from subprocess import PIPE, Popen


# Courtesy of https://stackoverflow.com/questions/3503879/assign-output-of-os-system-to-a-variable-and-prevent-it-from-being-displayed-on
def _command_line(command: str):
  process = Popen(
    args=command,
    stdout=PIPE,
    shell=True,
  )
  return process.communicate()[0]


def _find_pwm_fan_path() -> str:
  """Returns cur_state folder system path of pwm-fan."""
  line_number = None
  str_to_find = 'pwm-fan'
  base_path = '/sys/class/thermal/cooling_device'
  result = _command_line(f'cat {base_path}*/type')

  for index, item in enumerate(result.split()):
    if str_to_find in str(item):
      line_number = index
      break

  return f'{base_path}{line_number:d}/cur_state'


def get_pwm_fan_speed(value: int = 0) -> int:
  """Returns value of pwm-fan system path."""
  value = _command_line(f'cat {_find_pwm_fan_path()}')

  return int(value.decode("utf-8").strip())


def set_pwm_fan_speed(value: int = 0) -> None:
  """Writes value to pwm-fan system path, e.g.: set_pwm_fan_speed(4)"""
  if value < 0 or value > 4:
    raise ValueError(f'pwm-fan value is unexpected {value}')

  _command_line(f'echo {value} > {_find_pwm_fan_path()}')
