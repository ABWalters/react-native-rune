// The drawing thread's queue.
#pragma once

#include "backend.h"

#include <deque>
#include <functional>
#include <mutex>

namespace rnhost {

using Task = std::function<void()>;

// Tasks for the drawing thread, run when the library calls back `wake`.
class MainQueue {
 public:
  void post(Task task) {
    bool first;
    {
      std::lock_guard lock(mutex_);
      first = tasks_.empty();
      tasks_.push_back(std::move(task));
    }
    if (first) wake_();
  }
  void drain() {
    std::deque<Task> tasks;
    {
      std::lock_guard lock(mutex_);
      tasks.swap(tasks_);
    }
    for (auto &task : tasks) task();
  }
  void setWake(void (*wake)()) { wake_ = wake; }

 private:
  std::mutex mutex_;
  std::deque<Task> tasks_;
  void (*wake_)() = nullptr;
};

}  // namespace rnhost
