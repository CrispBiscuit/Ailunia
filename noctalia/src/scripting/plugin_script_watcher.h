#pragma once

#include "core/files/file_watcher.h"

#include <filesystem>
#include <span>
#include <vector>

namespace scripting {

  class PluginScriptWatcher {
  public:
    PluginScriptWatcher() = default;
    ~PluginScriptWatcher();

    PluginScriptWatcher(const PluginScriptWatcher&) = delete;
    PluginScriptWatcher& operator=(const PluginScriptWatcher&) = delete;

    void start(FileWatcher* watcher, std::filesystem::path entryPath, FileWatcher::Callback callback);
    void stop();
    // While a load is incomplete, keep the last working dependencies as
    // recovery watches in addition to this attempt's successful requires.
    void setModulePaths(std::span<const std::filesystem::path> paths, bool incomplete = false);

  private:
    void rebuild(std::span<const std::filesystem::path> partial = {});

    FileWatcher* m_watcher = nullptr;
    std::filesystem::path m_entryPath;
    FileWatcher::Callback m_callback;
    std::vector<std::filesystem::path> m_modulePaths;
    std::vector<FileWatcher::WatchId> m_watchIds;
    bool m_active = false;
    bool m_incomplete = false;
  };

} // namespace scripting
