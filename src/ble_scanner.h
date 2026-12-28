#pragma once

#include "device_store.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace beacon {

class BleScanner {
public:
    explicit BleScanner(DeviceStore* store);
    ~BleScanner();

    BleScanner(const BleScanner&) = delete;
    BleScanner& operator=(const BleScanner&) = delete;

    bool Start();
    void Stop();

    bool IsRunning() const { return running_.load(); }
    std::string StatusMessage() const;

private:
    void WorkerMain();
    void SetStatus(const std::string& msg);

    DeviceStore* store_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stop_requested_{false};
    void* stop_event_ = nullptr; // HANDLE
    std::thread worker_;
    mutable std::mutex status_mutex_;
    std::string status_msg_;
};

} // namespace beacon
