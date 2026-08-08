"""State machine to store state of fan."""
from enum import Enum

from pwm_fan import get_pwm_fan_speed


class FanState(Enum):
  FAN_OFF = 0
  FAN_ON = 1


class TempThreshold():
  TEMP_ON = 65.
  TEMP_OFF = 60.


class StateMachine:

  def __init__(self):
    self.state = self.get_fan_state()


  def get_fan_state(self):
    if get_pwm_fan_speed() == 0:
      return FanState.FAN_OFF
    else:
      return FanState.FAN_ON


  # Returns true if state has changed, false otherwise.
  def update_state(self, soc_temp: float, is_fan: bool = True):
    # Update fan state - it may have been changed outside this process.
    self.state = self.get_fan_state()

    # TODO(guy): how to enumerate fan speeds 1 through 3.
    if (self.state == FanState.FAN_ON and
      not is_fan):
      self.state = FanState.FAN_OFF
      return True
    elif (self.state == FanState.FAN_OFF and
      soc_temp > TempThreshold.TEMP_ON and
      is_fan):
      self.state = FanState.FAN_ON
      return True
    elif (self.state == FanState.FAN_ON and
          soc_temp < TempThreshold.TEMP_OFF):
      self.state = FanState.FAN_OFF
      return True
    return False


  def fan_on(self):
    # TODO(guy): how to enumerate fan speeds 1 through 3.
    return self.state == FanState.FAN_ON
