#include "scripting/script_worker_pool.h"

#include <algorithm>
#include <utility>

namespace scripting {

  ScriptWorkerPool& ScriptWorkerPool::instance() {
    static ScriptWorkerPool pool;
    return pool;
  }

  ScriptWorkerPool::ScriptWorkerPool(std::size_t workerCount)
      : m_queue("ail-script", std::clamp<std::size_t>(workerCount, 1, 8), DemandQueue::Shutdown::Drain) {}

  void ScriptWorkerPool::post(std::function<void()> task) {
    m_queue.post(std::move(task));
  }

} // namespace scripting
