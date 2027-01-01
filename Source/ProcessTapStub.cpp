#include "ProcessTap.h"

// Nicht-Apple-Plattformen: kein Process Tap.
struct ProcessTap::Impl {};

ProcessTap::ProcessTap() = default;
ProcessTap::~ProcessTap() = default;
bool ProcessTap::isSupported() { return false; }
void ProcessTap::start (Callback) {}
void ProcessTap::stop() {}
bool ProcessTap::isActive() const { return false; }
double ProcessTap::getPagePlayingSeconds() const { return 0.0; }
juce::String ProcessTap::getHostAppName() { return "your DAW"; }
void ProcessTap::openPrivacySettings() {}
juce::String ProcessTap::getStatus() const { return "System tap needs macOS 14.2 or newer"; }
