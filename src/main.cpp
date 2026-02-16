#include "Compositor.hpp"
#include "Config.hpp"
#include "Output.hpp"
#include "Renderer.hpp"
#include "ShaderProgram.hpp"
#include "IPC.hpp"

#include <wayland-client.h>
#include <cstdio>
#include <cstring>
#include <csignal>
#include <string>
#include <vector>

static Compositor* g_compositor = nullptr;

static void signalHandler(int) {
    if (g_compositor) g_compositor->stop();
}

static void printUsage(const char* argv0) {
    fprintf(stderr,
        "Usage: %s [options]\n"
        "\n"
        "Options:\n"
        "  -c, --config <path>     Config file path\n"
        "  -m, --monitor <name>    Target monitor (default: all)\n"
        "  -s, --shader <path>     Shader file path (Shadertoy format)\n"
        "  -r, --raw <vert:frag>   Raw vertex:fragment shader paths\n"
        "  -f, --fps <value>       Target FPS (default: 60)\n"
        "      --list-monitors     List available monitors and exit\n"
        "      --init              Generate a config file and exit\n"
        "  -h, --help              Show this help\n"
        "\n"
        "IPC commands (via shaderpaperctl):\n"
        "  shader <monitor> <path> [mode]   Change shader\n"
        "  pause                            Pause rendering\n"
        "  resume                           Resume rendering\n"
        "  reload                           Reload config\n"
        "  fps <value>                      Change target FPS\n"
        "\n"
        "Quick start:\n"
        "  %s --list-monitors               # see your monitor names\n"
        "  %s --init                        # generate ~/.config/shaderpaper/shaderpaper.conf\n"
        "  %s -s gradient_wave.glsl         # run a shader on all monitors\n"
        "  %s -m DP-1 -s plasma.glsl        # run on a specific monitor\n",
        argv0, argv0, argv0, argv0, argv0);
}

// --- Lightweight Wayland monitor discovery (no EGL / layer-shell) ---

struct DiscoveredOutput {
    wl_output* wlOutput;
    std::string name;
    int32_t width = 0;
    int32_t height = 0;
    int32_t refreshRate = 0; // mHz
};

struct DiscoveryState {
    std::vector<std::unique_ptr<DiscoveredOutput>> outputs;
};

static void discOutputGeometry(void*, wl_output*, int32_t, int32_t, int32_t, int32_t,
                               int32_t, const char*, const char*, int32_t) {}
static void discOutputMode(void* data, wl_output*, uint32_t flags,
                           int32_t w, int32_t h, int32_t refresh) {
    auto* o = static_cast<DiscoveredOutput*>(data);
    if (flags & WL_OUTPUT_MODE_CURRENT) {
        o->width = w;
        o->height = h;
        o->refreshRate = refresh;
    }
}
static void discOutputDone(void*, wl_output*) {}
static void discOutputScale(void*, wl_output*, int32_t) {}
static void discOutputName(void* data, wl_output*, const char* name) {
    auto* o = static_cast<DiscoveredOutput*>(data);
    o->name = name;
}
static void discOutputDesc(void*, wl_output*, const char*) {}

static const wl_output_listener discOutputListener = {
    .geometry = discOutputGeometry,
    .mode = discOutputMode,
    .done = discOutputDone,
    .scale = discOutputScale,
    .name = discOutputName,
    .description = discOutputDesc,
};

static void discRegistryGlobal(void* data, wl_registry* registry,
                               uint32_t name, const char* interface, uint32_t) {
    auto* state = static_cast<DiscoveryState*>(data);
    if (strcmp(interface, wl_output_interface.name) == 0) {
        auto* wlOutput = static_cast<wl_output*>(
            wl_registry_bind(registry, name, &wl_output_interface, 4));
        auto out = std::make_unique<DiscoveredOutput>();
        out->wlOutput = wlOutput;
        wl_output_add_listener(wlOutput, &discOutputListener, out.get());
        state->outputs.push_back(std::move(out));
    }
}

static void discRegistryGlobalRemove(void*, wl_registry*, uint32_t) {}

static const wl_registry_listener discRegistryListener = {
    .global = discRegistryGlobal,
    .global_remove = discRegistryGlobalRemove,
};

static bool discoverMonitors(std::vector<DiscoveredOutput>& out) {
    wl_display* display = wl_display_connect(nullptr);
    if (!display) {
        fprintf(stderr, "Failed to connect to Wayland display\n");
        return false;
    }

    DiscoveryState state;
    wl_registry* registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &discRegistryListener, &state);
    wl_display_roundtrip(display);
    wl_display_roundtrip(display); // second roundtrip for output info

    out.clear();
    for (auto& ptr : state.outputs) {
        if (ptr->wlOutput) wl_output_destroy(ptr->wlOutput);
        ptr->wlOutput = nullptr;
        out.push_back(std::move(*ptr));
    }

    wl_registry_destroy(registry);
    wl_display_disconnect(display);
    return true;
}

// --- end monitor discovery ---

static void applyConfig(Compositor* compositor, Config* config) {
    for (auto& output : compositor->outputs()) {
        const auto* mc = config->findMonitor(output->outputName());
        if (!mc) continue;

        auto program = std::make_unique<ShaderProgram>(compositor->renderer());

        if (mc->mode == "raw") {
            auto colon = mc->shaderPath.find(':');
            if (colon != std::string::npos) {
                std::string vert = mc->shaderPath.substr(0, colon);
                std::string frag = mc->shaderPath.substr(colon + 1);
                program->loadRaw(vert, frag);
            } else {
                program->loadRaw("", mc->shaderPath);
            }
        } else {
            program->loadShadertoy(mc->shaderPath);
        }

        output->setShaderProgram(std::move(program));
    }
}

static void loadShaderForOutput(Compositor* compositor, const std::string& monitorName,
                                const std::string& path, const std::string& mode) {
    for (auto& output : compositor->outputs()) {
        if (!monitorName.empty() && output->outputName() != monitorName)
            continue;

        auto program = std::make_unique<ShaderProgram>(compositor->renderer());

        if (mode == "raw") {
            auto colon = path.find(':');
            if (colon != std::string::npos) {
                program->loadRaw(path.substr(0, colon), path.substr(colon + 1));
            } else {
                program->loadRaw("", path);
            }
        } else {
            program->loadShadertoy(path);
        }

        output->setShaderProgram(std::move(program));
    }
}

int main(int argc, char* argv[]) {
    std::string configPath;
    std::string monitorName;
    std::string shaderPath;
    std::string rawShaderPaths;
    int fps = 0;
    bool listMonitors = false;
    bool initConfig = false;

    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "-c") == 0 || strcmp(argv[i], "--config") == 0) && i + 1 < argc) {
            configPath = argv[++i];
        } else if ((strcmp(argv[i], "-m") == 0 || strcmp(argv[i], "--monitor") == 0) && i + 1 < argc) {
            monitorName = argv[++i];
        } else if ((strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--shader") == 0) && i + 1 < argc) {
            shaderPath = argv[++i];
        } else if ((strcmp(argv[i], "-r") == 0 || strcmp(argv[i], "--raw") == 0) && i + 1 < argc) {
            rawShaderPaths = argv[++i];
        } else if ((strcmp(argv[i], "-f") == 0 || strcmp(argv[i], "--fps") == 0) && i + 1 < argc) {
            fps = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--list-monitors") == 0) {
            listMonitors = true;
        } else if (strcmp(argv[i], "--init") == 0) {
            initConfig = true;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printUsage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            printUsage(argv[0]);
            return 1;
        }
    }

    // Handle --list-monitors
    if (listMonitors) {
        std::vector<DiscoveredOutput> outputs;
        if (!discoverMonitors(outputs))
            return 1;
        if (outputs.empty()) {
            printf("No monitors found.\n");
        } else {
            for (const auto& o : outputs) {
                printf("%s (%dx%d @ %dHz)\n",
                       o.name.c_str(), o.width, o.height, o.refreshRate / 1000);
            }
        }
        return 0;
    }

    // Handle --init
    if (initConfig) {
        std::vector<DiscoveredOutput> outputs;
        if (!discoverMonitors(outputs))
            return 1;

        std::vector<Config::OutputInfo> infos;
        for (const auto& o : outputs) {
            infos.push_back({o.name, o.width, o.height, o.refreshRate});
        }

        std::string path = configPath.empty() ? Config::defaultConfigPath() : configPath;
        if (Config::generate(infos, path)) {
            printf("%s\n", path.c_str());
            return 0;
        }
        return 1;
    }

    // Setup signal handlers
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    // Load config
    Config config;
    config.load(configPath);

    // Create compositor
    Compositor compositor;
    compositor.setConfig(&config);
    g_compositor = &compositor;

    if (fps > 0)
        compositor.setTargetFps(fps);
    else if (config.fps() > 0)
        compositor.setTargetFps(config.fps());

    if (!compositor.connect()) {
        fprintf(stderr, "Failed to initialize Wayland connection\n");
        return 1;
    }

    // Initialize quad geometry (needs GL context)
    if (!compositor.outputs().empty()) {
        auto* firstSurface = compositor.outputs()[0]->layerSurface();
        if (firstSurface) {
            compositor.renderer()->makeCurrent(firstSurface);
            compositor.renderer()->initQuad();
        }
    }

    // Apply shader configuration
    if (!shaderPath.empty()) {
        loadShaderForOutput(&compositor, monitorName, shaderPath, "shadertoy");
    } else if (!rawShaderPaths.empty()) {
        loadShaderForOutput(&compositor, monitorName, rawShaderPaths, "raw");
    } else {
        applyConfig(&compositor, &config);
    }

    // Check that at least one output has a shader
    bool hasShader = false;
    for (auto& output : compositor.outputs()) {
        if (output->shaderProgram()) {
            hasShader = true;
            break;
        }
    }

    if (!hasShader) {
        fprintf(stderr, "No shaders configured. Use -s <shader.glsl> or configure in %s\n",
                Config::defaultConfigPath().c_str());
        // Load a default gradient shader so the user sees something
        static const char* defaultShader =
            "void mainImage(out vec4 fragColor, in vec2 fragCoord) {\n"
            "    vec2 uv = fragCoord / iResolution.xy;\n"
            "    fragColor = vec4(uv.x * 0.1, 0.0, uv.y * 0.2, 1.0);\n"
            "}\n";

        // Write temporary default shader
        std::string tmpPath = "/tmp/shaderpaper_default.glsl";
        FILE* f = fopen(tmpPath.c_str(), "w");
        if (f) {
            fputs(defaultShader, f);
            fclose(f);
            loadShaderForOutput(&compositor, "", tmpPath, "shadertoy");
        }
    }

    // Start IPC
    IPC ipc(&compositor);
    ipc.start();
    ipc.setCommandHandler([&](const std::string& command, const std::string& args) {
        if (command == "shader") {
            // Parse: <monitor> <path> [mode]
            std::string mon, path, mode = "shadertoy";
            auto sp1 = args.find(' ');
            if (sp1 != std::string::npos) {
                mon = args.substr(0, sp1);
                auto rest = args.substr(sp1 + 1);
                auto sp2 = rest.find(' ');
                if (sp2 != std::string::npos) {
                    path = rest.substr(0, sp2);
                    mode = rest.substr(sp2 + 1);
                } else {
                    path = rest;
                }
            }
            if (!path.empty()) {
                loadShaderForOutput(&compositor, mon, path, mode);
            }
        } else if (command == "pause") {
            compositor.setPaused(true);
            fprintf(stderr, "Rendering paused\n");
        } else if (command == "resume") {
            compositor.setPaused(false);
            fprintf(stderr, "Rendering resumed\n");
        } else if (command == "reload") {
            config.load(configPath);
            compositor.setTargetFps(config.fps());
            applyConfig(&compositor, &config);
            fprintf(stderr, "Config reloaded\n");
        } else if (command == "fps") {
            int newFps = std::stoi(args);
            if (newFps > 0 && newFps <= 240) {
                compositor.setTargetFps(newFps);
                fprintf(stderr, "FPS set to %d\n", newFps);
            }
        }
    });

    compositor.setTickCallback([&ipc]() { ipc.poll(); });

    fprintf(stderr, "shaderpaper running (fps=%d)\n", compositor.targetFps());

    // Main loop
    compositor.run();

    fprintf(stderr, "shaderpaper exiting\n");
    return 0;
}
