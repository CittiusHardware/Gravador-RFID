#include "RfidStartupGate.h"
namespace rfidstartup {
Gate::Gate() : state_(State::RetryRequired), readyDeadline_(0) {}
void Gate::initializationResult(bool success, unsigned long now) {
  if (!success) { state_=State::RetryRequired; return; }
  state_=State::ReadyMessage;
  readyDeadline_=now+1500UL;
}
bool Gate::update(unsigned long now) {
  if (state_==State::ReadyMessage && static_cast<long>(now-readyDeadline_)>=0)
    state_=State::Running;
  return state_==State::Running;
}
bool Gate::retryRequested(bool enterPressed) const {
  return state_==State::RetryRequired && enterPressed;
}
bool Gate::operationsEnabled() const { return state_==State::Running; }
State Gate::state() const { return state_; }
}
