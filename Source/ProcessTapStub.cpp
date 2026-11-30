#include "ProcessTap.h"

// Nicht-Apple-Plattformen: kein Process Tap.
struct ProcessTap::Impl {};

ProcessTap::ProcessTap() = default;
ProcessTap::~ProcessTap() = default;
bool ProcessTap::isSupported() { return false; }
void ProcessTap::start (Callback) {}
void ProcessTap::setTarget (Target, const juce::String&, const juce::String&) {}
std::vector<ProcessTap::App> ProcessTap::listApps() { return {}; }
void ProcessTap::stop() {}
bool ProcessTap::isActive() const { return false; }
juce::String ProcessTap::getStatus() const { return "System tap needs macOS 14.2 or newer"; }
