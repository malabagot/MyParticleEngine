#pragma once
#include <vector>
#include "particle.h"
#include "spatialHasher.h"

// Threaded versions of the physics steps. main calls these instead of the physics.cpp functions.
// Each one returns only after all its threads have finished.

// Even split: every particle is independent, so particle_list is cut into equal index ranges.
void threadedVerletIntegration(std::vector<Particle>& particle_list, double dt, int numThreads);
void threadedWallCollisions(std::vector<Particle>& particle_list, int numThreads);

// Strip split: work is divided by grid columns, not particle indexes (even strips, then odd strips).
void threadedBallCollisions(std::vector<Particle>& particle_list, spatialGrid& screenGrid, int numThreads);
