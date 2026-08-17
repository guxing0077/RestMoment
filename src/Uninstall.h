#pragma once

namespace UninstallService {
  void Run(bool deleteLocalConfig);
}

namespace AutoStartService {
  bool IsEnabled();
  void SetEnabled(bool enabled);
}
