// Headless benchmark: runs the physics with no window and no rendering,
// then prints how long each frame took (split by phase) for several thread counts.
// Links against `physics` only.
#include <chrono>
#include <iomanip>
#include <iostream>
#include <vector>
#include "config.h"
#include "parallel.h"
#include "particle.h"
#include "physics.h"
#include "spatialHasher.h"

// Benchmark settings
const int totalFrames = 600;    // 10 seconds of simulation at 60 fps
const int numberOfSamples = 100; // how many frames get timed during those 10 seconds
const int framesBetweenSamples = totalFrames / numberOfSamples; // = 6, so a frame is timed every 0.1 seconds
const double maxMsPerFrame = 1000; // stop testing if one frame takes over 1 second (brute force gets this slow)
const std::vector<int> particleCounts = {1000, 2500, 5000, 10000, 25000, 50000, 75000, 100000};
const std::vector<int> threadCounts = {1, 2, 4, 8};

using Clock = std::chrono::steady_clock;

double msBetween(Clock::time_point start, Clock::time_point end) {
    return std::chrono::duration<double, std::milli>(end - start).count();
}

// Time spent in each phase of a frame, in ms.
struct PhaseTimes {
    double integrate = 0;
    double grid = 0;       // reconstructSpatialGrid (serial on purpose, see Amdahl's law)
    double collisions = 0; // ball-ball
    double walls = 0;

    double total() const { return integrate + grid + collisions + walls; }

    PhaseTimes& operator+=(const PhaseTimes& other) {
        integrate += other.integrate;
        grid += other.grid;
        collisions += other.collisions;
        walls += other.walls;
        return *this;
    }
};

// Places `count` particles in neat rows starting at the bottom-left of the world,
// at rest, with the same gravity as particleSpawnOnClick uses.
std::vector<Particle> spawnParticles(int count) {
    std::vector<Particle> particle_list;
    double spacing = ballDiameter * 1.1; // small gap so they don't start overlapping
    int particlesPerRow = (int)((worldWidth - ballDiameter) / spacing);

    for (int i = 0; i < count; i++) {
        double x = ballRadius + (i % particlesPerRow) * spacing;
        double y = ballRadius + (i / particlesPerRow) * spacing;
        Particle p {{x, y}, {x, y}, {0.0, -30}, 0, 0}; // previous == current means velocity starts at 0
        particle_list.push_back(p);
    }
    return particle_list;
}

// One frame of physics: same substep loop as main.cpp, minus input and drawing.
// Returns how long each phase took.
PhaseTimes stepOneFrame(std::vector<Particle>& particle_list, spatialGrid& screenGrid, int threads) {
    PhaseTimes times;
    for (int substepCounter = 0; substepCounter < numberOfSubsteps; substepCounter++) {
        auto start = Clock::now();
        threadedVerletIntegration(particle_list, dt / numberOfSubsteps, threads);
        auto afterIntegrate = Clock::now();

        auto afterGrid = afterIntegrate;
        if (useSpatialHashing) {
            reconstructSpatialGrid(screenGrid, particle_list);
            afterGrid = Clock::now();
            threadedBallCollisions(particle_list, screenGrid, threads);
        } else {
            bruteForceBallCollisions(particle_list); // brute force stays single-threaded
        }
        auto afterCollisions = Clock::now();

        threadedWallCollisions(particle_list, threads);
        auto afterWalls = Clock::now();

        times.integrate += msBetween(start, afterIntegrate);
        times.grid += msBetween(afterIntegrate, afterGrid);
        times.collisions += msBetween(afterGrid, afterCollisions);
        times.walls += msBetween(afterCollisions, afterWalls);
    }
    return times;
}

// Runs a 10 second simulation, timing one frame every `framesBetweenSamples` frames,
// and returns the average phase times of those sampled frames.
// Returns false if any single frame takes longer than maxMsPerFrame (too slow to be worth finishing).
bool runBenchmark(int particleCount, int threads, PhaseTimes& average) {
    std::vector<Particle> particle_list = spawnParticles(particleCount);
    spatialGrid screenGrid = initializeSpatialGrid();
    PhaseTimes sampled;

    for (int frame = 0; frame < totalFrames; frame++) {
        // every frame is timed so we can spot a too-slow one, but only sample frames count towards the average
        PhaseTimes frameTimes = stepOneFrame(particle_list, screenGrid, threads);
        if (frameTimes.total() > maxMsPerFrame) {
            return false;
        }
        if (frame % framesBetweenSamples == 0) {
            sampled += frameTimes;
        }
    }

    average.integrate = sampled.integrate / numberOfSamples;
    average.grid = sampled.grid / numberOfSamples;
    average.collisions = sampled.collisions / numberOfSamples;
    average.walls = sampled.walls / numberOfSamples;
    return true;
}

int main() {
    std::cout << "Mode: " << (useSpatialHashing ? "spatial hashing" : "brute force") << "\n";
    std::cout << totalFrames << " frames per run, " << numberOfSubsteps << " substeps per frame, "
              << numberOfSamples << " frames sampled\n\n";

    std::cout << std::fixed << std::setprecision(2);
    std::cout << std::setw(9) << "particles" << std::setw(9) << "threads"
              << std::setw(11) << "integrate" << std::setw(9) << "grid"
              << std::setw(12) << "collisions" << std::setw(9) << "walls"
              << std::setw(10) << "total ms" << std::setw(10) << "speed-up" << "\n";

    for (int count : particleCounts) {
        double singleThreadTotal = 0;
        bool tooSlow = false;

        for (int threads : threadCounts) {
            PhaseTimes average;
            if (!runBenchmark(count, threads, average)) {
                std::cout << count << " particles, " << threads << " threads: a frame took over "
                          << maxMsPerFrame / 1000 << " seconds, stopping here.\n";
                tooSlow = true;
                break;
            }
            if (threads == 1) {
                singleThreadTotal = average.total();
            }
            std::cout << std::setw(9) << count << std::setw(9) << threads
                      << std::setw(11) << average.integrate << std::setw(9) << average.grid
                      << std::setw(12) << average.collisions << std::setw(9) << average.walls
                      << std::setw(10) << average.total()
                      << std::setw(9) << singleThreadTotal / average.total() << "x\n";
        }
        std::cout << "\n";
        if (tooSlow) {
            break; // bigger counts would only be slower
        }
    }
}
