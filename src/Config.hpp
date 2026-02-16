#pragma once

#include <string>
#include <vector>

enum class ShaderMode;

struct MonitorConfig {
    std::string monitorName;
    std::string shaderPath;   // For shadertoy: single file. For raw: "vert:frag"
    std::string mode;         // "shadertoy" or "raw"
};

class Config {
public:
    Config();

    bool load(const std::string& path = "");

    int fps() const { return m_fps; }
    const std::vector<MonitorConfig>& monitors() const { return m_monitors; }

    const MonitorConfig* findMonitor(const std::string& name) const;

    static std::string defaultConfigPath();

    struct OutputInfo {
        std::string name;
        int32_t width;
        int32_t height;
        int32_t refreshRate; // mHz
    };
    static bool generate(const std::vector<OutputInfo>& outputs, const std::string& configPath);

private:
    void parseLine(const std::string& line);

    int m_fps = 60;
    std::vector<MonitorConfig> m_monitors;
};
