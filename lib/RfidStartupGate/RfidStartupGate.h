#pragma once
#include <Arduino.h>
namespace rfidstartup {
enum class State : uint8_t { RetryRequired, ReadyMessage, Running };
class Gate {
 public:
  Gate();
  void initializationResult(bool success, unsigned long now);
  bool update(unsigned long now);
  bool retryRequested(bool enterPressed) const;
  bool operationsEnabled() const;
  State state() const;
 private:
  State state_;
  unsigned long readyDeadline_;
};
}
