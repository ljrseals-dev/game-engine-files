// Reproducible, repeated wall-clock benchmarks for the existing C++17 engine paths.
// Results are measurements, not performance guarantees. GPU and process-memory counters
// are deliberately omitted until a backend/platform instrumentation source exists.
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "eng/scene.hpp"
#include "graphics/renderer.hpp"
#include "physics/physics_world.hpp"
#include "pipeline/hdr.hpp"
#include "runtime/application.hpp"
#include "scene/scene.hpp"

namespace {
using Clock = std::chrono::steady_clock;

struct Summary {
    std::string name;
    std::vector<double> samples_ms;
    double mean_ms = 0.0, median_ms = 0.0, p90_ms = 0.0, p95_ms = 0.0;
    double p99_ms = 0.0, min_ms = 0.0, max_ms = 0.0, stddev_ms = 0.0;
};

double Quantile(const std::vector<double>& sorted, double q) {
    if (sorted.empty()) return 0.0;
    const auto rank = static_cast<std::size_t>(std::ceil(q * sorted.size()));
    return sorted[std::min(sorted.size() - 1, rank == 0 ? 0 : rank - 1)];
}

Summary Summarize(const std::string& name, std::vector<double> samples) {
    if (samples.empty()) throw std::runtime_error("benchmark produced no samples: " + name);
    Summary out;
    out.name = name;
    out.samples_ms = std::move(samples);
    std::vector<double> sorted = out.samples_ms;
    std::sort(sorted.begin(), sorted.end());
    out.mean_ms = std::accumulate(sorted.begin(), sorted.end(), 0.0) / sorted.size();
    out.median_ms = Quantile(sorted, 0.50);
    out.p90_ms = Quantile(sorted, 0.90);
    out.p95_ms = Quantile(sorted, 0.95);
    out.p99_ms = Quantile(sorted, 0.99);
    out.min_ms = sorted.front();
    out.max_ms = sorted.back();
    double sum_sq = 0.0;
    for (double value : sorted) {
        const double delta = value - out.mean_ms;
        sum_sq += delta * delta;
    }
    out.stddev_ms = std::sqrt(sum_sq / sorted.size());
    return out;
}

template <class Factory>
Summary Measure(const std::string& name, Factory make_work, int warmup, int repetitions) {
    for (int i = 0; i < warmup; ++i) {
        auto work = make_work();
        work();
    }
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(repetitions));
    for (int i = 0; i < repetitions; ++i) {
        auto work = make_work(); // reset identical workload outside the timed region
        const auto start = Clock::now();
        work();
        const auto stop = Clock::now();
        const double elapsed = std::chrono::duration<double, std::milli>(stop - start).count();
        if (!std::isfinite(elapsed) || elapsed < 0.0)
            throw std::runtime_error("invalid clock sample in benchmark: " + name);
        samples.push_back(elapsed);
    }
    return Summarize(name, std::move(samples));
}

void SelfTestStatistics() {
    const auto s = Summarize("self-test", {1.0, 2.0, 3.0, 4.0, 5.0});
    if (s.mean_ms != 3.0 || s.median_ms != 3.0 || s.p95_ms != 5.0 ||
        s.p99_ms != 5.0 || s.min_ms != 1.0 || s.max_ms != 5.0)
        throw std::runtime_error("benchmark statistics self-test failed");
}

struct Options {
    int warmup = 2;
    int repetitions = 15;
    std::string scenes_dir = std::string(UE_SOURCE_DIR) + "/scenes";
    std::string json_path = "ue-perf-baseline.json";
    std::string markdown_path = "ue-perf-baseline.md";
};

int ParsePositive(const char* value, const char* option, bool allow_zero) {
    char* end = nullptr;
    errno = 0;
    const long parsed = std::strtol(value, &end, 10);
    if (errno || end == value || *end != '\0' || parsed < (allow_zero ? 0 : 1) || parsed > 10000)
        throw std::runtime_error(std::string("invalid value for ") + option);
    return static_cast<int>(parsed);
}

Options ParseOptions(int argc, char** argv) {
    Options options;
    bool scene_dir_set = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--warmup" && i + 1 < argc)
            options.warmup = ParsePositive(argv[++i], "--warmup", true);
        else if (arg == "--repetitions" && i + 1 < argc)
            options.repetitions = ParsePositive(argv[++i], "--repetitions", false);
        else if (arg == "--json" && i + 1 < argc)
            options.json_path = argv[++i];
        else if (arg == "--markdown" && i + 1 < argc)
            options.markdown_path = argv[++i];
        else if (arg == "--scene-dir" && i + 1 < argc) {
            options.scenes_dir = argv[++i];
            scene_dir_set = true;
        } else if (arg == "--help") {
            std::cout << "ue_bench [SCENES_DIR] [--warmup N] [--repetitions N] [--json PATH] [--markdown PATH]\n";
            std::exit(0);
        } else if (!arg.empty() && arg[0] != '-' && !scene_dir_set) {
            options.scenes_dir = arg;
            scene_dir_set = true;
        } else {
            throw std::runtime_error("unknown or incomplete argument: " + arg);
        }
    }
    return options;
}

std::vector<Summary> RunBenchmarks(const Options& options) {
    using namespace ue;
    std::vector<Summary> results;

    results.push_back(Measure("world_multi_scene_3000_fixed_steps", [&options] {
        auto host = std::make_shared<runtime::HeadlessHost>();
        host->Init();
        auto loader = std::make_shared<eng::SceneLoader>();
        auto desc = std::make_shared<eng::SceneDesc>();
        const auto status = scene::LoadFile(host->GetEngine().GetWorld(), *loader,
                                             options.scenes_dir + "/multi.scene", *desc);
        if (!status) throw std::runtime_error(status.ToString());
        return [host] { host->RunSteps(3000); };
    }, options.warmup, options.repetitions));

    results.push_back(Measure("canvas_multi_scene_640x360_100_frames", [&options] {
        auto host = std::make_shared<runtime::HeadlessHost>();
        host->Init();
        auto loader = std::make_shared<eng::SceneLoader>();
        auto desc = std::make_shared<eng::SceneDesc>();
        const auto status = scene::LoadFile(host->GetEngine().GetWorld(), *loader,
                                             options.scenes_dir + "/multi.scene", *desc);
        if (!status) throw std::runtime_error(status.ToString());
        auto canvas = std::make_shared<eng::Canvas>(640, 360);
        return [host, desc, canvas] {
            for (int frame = 0; frame < 100; ++frame) host->RenderTo(*canvas, desc->views);
        };
    }, options.warmup, options.repetitions));

    results.push_back(Measure("physics_1001_bodies_120_steps", [] {
        auto world = std::make_shared<physics::PhysicsWorld>();
        for (int i = 0; i < 1000; ++i) {
            physics::BodyDesc body;
            body.position = {static_cast<float>(i % 40) * 0.6f,
                             static_cast<float>(i / 40) * 0.6f + 0.5f};
            body.shape = physics::Shape::Circle(0.25f);
            world->AddBody(body);
        }
        physics::BodyDesc ground;
        ground.mass = 0.0f;
        ground.shape = physics::Shape::Box(30, 0.5f);
        ground.position = {12, -0.5f};
        world->AddBody(ground);
        return [world] {
            for (int step = 0; step < 120; ++step) world->Step(1.0f / 60.0f);
        };
    }, options.warmup, options.repetitions));

    results.push_back(Measure("software_renderer_500_circles_50_frames_640x360", [] {
        auto created = graphics::Renderer::Create(640, 360);
        if (!created) throw std::runtime_error(created.status().ToString());
        auto renderer = std::make_shared<graphics::Renderer>(std::move(created.value()));
        graphics::Camera2D camera;
        camera.zoom = 30.0f;
        auto view_status = renderer->SetViews({{graphics::Viewport{0, 0, 640, 360}, camera}});
        if (!view_status) throw std::runtime_error(view_status.ToString());
        return [renderer] {
            for (int frame = 0; frame < 50; ++frame) {
                renderer->BeginFrame();
                for (int i = 0; i < 500; ++i) {
                    const bool submitted = renderer->DrawCircle(
                        0, {static_cast<float>(i % 20) - 10.0f,
                            static_cast<float>(i / 20) - 12.0f},
                        0.4f, graphics::Material::Opaque(0.5f, 0.6f, 0.9f));
                    if (!submitted) throw std::runtime_error("renderer rejected deterministic benchmark draw");
                }
                auto frame_result = renderer->EndFrame();
                if (!frame_result) throw std::runtime_error(frame_result.status().ToString());
            }
        };
    }, options.warmup, options.repetitions));

    results.push_back(Measure("hdr_resolve_640x360_10_iterations", [] {
        auto created = graphics::Renderer::Create(640, 360);
        if (!created) throw std::runtime_error(created.status().ToString());
        auto renderer = std::make_shared<graphics::Renderer>(std::move(created.value()));
        renderer->BeginFrame();
        for (int y = 0; y < 360; y += 8) {
            for (int x = 0; x < 640; x += 8) {
                renderer->DrawScreenRect(0, static_cast<float>(x), static_cast<float>(y),
                    static_cast<float>(x + 8), static_cast<float>(y + 8),
                    graphics::Material::Opaque((x % 256) / 255.0f,
                                               (y % 256) / 255.0f, 0.35f));
            }
        }
        auto frame_result = renderer->EndFrame();
        if (!frame_result) throw std::runtime_error(frame_result.status().ToString());
        RenderSettingsEx settings;
        settings.bloom.threshold = 0.5f;
        return [renderer, settings] {
            for (int i = 0; i < 10; ++i) {
                auto image = renderer->Resolve(settings);
                if (!image) throw std::runtime_error(image.status().ToString());
            }
        };
    }, options.warmup, options.repetitions));

    return results;
}

void WriteJson(const std::string& path, const Options& options,
               const std::vector<Summary>& results) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("cannot write JSON report: " + path);
    out << std::fixed << std::setprecision(6);
    out << "{\n  \"schema_version\": 1,\n"
        << "  \"suite\": \"UE-PERF-01-baseline\",\n"
        << "  \"mode\": \"baseline\",\n"
        << "  \"language_standard\": \"C++17\",\n"
        << "  \"clock\": \"steady_clock\",\n"
        << "  \"warmup_iterations\": " << options.warmup << ",\n"
        << "  \"repetitions\": " << options.repetitions << ",\n"
        << "  \"gpu_metrics\": \"unavailable: software renderer has no GPU backend\",\n"
        << "  \"memory_metrics\": \"unavailable: process and allocator instrumentation not yet integrated\",\n"
        << "  \"benchmarks\": [\n";
    for (std::size_t i = 0; i < results.size(); ++i) {
        const auto& s = results[i];
        out << "    {\"name\": \"" << s.name << "\", \"unit\": \"ms\", "
            << "\"mean\": " << s.mean_ms << ", \"median\": " << s.median_ms
            << ", \"p90\": " << s.p90_ms << ", \"p95\": " << s.p95_ms
            << ", \"p99\": " << s.p99_ms << ", \"min\": " << s.min_ms
            << ", \"max\": " << s.max_ms << ", \"stddev\": " << s.stddev_ms
            << ", \"raw_samples\": [";
        for (std::size_t j = 0; j < s.samples_ms.size(); ++j) {
            if (j) out << ", ";
            out << s.samples_ms[j];
        }
        out << "]}" << (i + 1 == results.size() ? "\n" : ",\n");
    }
    out << "  ]\n}\n";
    if (!out) throw std::runtime_error("failed while writing JSON report: " + path);
}

void WriteMarkdown(const std::string& path, const Options& options,
                   const std::vector<Summary>& results) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("cannot write Markdown report: " + path);
    out << "# UE-PERF-01 Baseline Benchmark\n\n"
        << "- Mode: baseline (existing implementation)\n"
        << "- Clock: std::chrono::steady_clock\n"
        << "- Scene directory: " << options.scenes_dir << "\n"
        << "- Warm-up iterations: " << options.warmup << "\n"
        << "- Measured repetitions: " << options.repetitions << "\n"
        << "- Runtime: C++17\n"
        << "- GPU metrics: unavailable; no implemented GPU renderer is present in this baseline.\n"
        << "- Memory metrics: unavailable; allocator/process-memory instrumentation is not yet integrated.\n\n"
        << "All values are measured milliseconds for the complete named workload. "
        << "Raw samples and full statistics are in the companion JSON file. "
        << "Compare only runs with matching hardware, OS, compiler, build mode, and workload.\n\n"
        << "| Workload | Mean | Median | P90 | P95 | P99 | Min | Max | Std. dev. |\n"
        << "|---|---:|---:|---:|---:|---:|---:|---:|---:|\n"
        << std::fixed << std::setprecision(4);
    for (const auto& s : results) {
        out << "| " << s.name << " | " << s.mean_ms << " | " << s.median_ms
            << " | " << s.p90_ms << " | " << s.p95_ms << " | " << s.p99_ms
            << " | " << s.min_ms << " | " << s.max_ms << " | " << s.stddev_ms << " |\n";
    }
    if (!out) throw std::runtime_error("failed while writing Markdown report: " + path);
}
} // namespace

int main(int argc, char** argv) {
    try {
        SelfTestStatistics();
        const Options options = ParseOptions(argc, argv);
        const auto results = RunBenchmarks(options);
        WriteJson(options.json_path, options, results);
        WriteMarkdown(options.markdown_path, options, results);
        std::cout << "UE-PERF-01 baseline reports written:\n"
                  << "  JSON: " << options.json_path << "\n"
                  << "  Markdown: " << options.markdown_path << "\n";
        for (const auto& s : results)
            std::cout << s.name << ": median=" << std::fixed << std::setprecision(4)
                      << s.median_ms << " ms, p95=" << s.p95_ms
                      << " ms, p99=" << s.p99_ms << " ms\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "ue_bench: " << error.what() << '\n';
        return 1;
    }
}
