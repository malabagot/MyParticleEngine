#include "parallel.h"
#include <thread>
#include <cmath>
#include <functional>
#include "physics.h"

void threadedVerletIntegration(std::vector<Particle>&particle_list, double dt, int numThreads) { //called by main.cpp it starts verlet integration in threads
    std::vector<std::thread> threadList; //The list we store our threads in
    int numberOfParticles = static_cast<int>(particle_list.size()); //Find out how many particles we gonna perform verlet on
    int chunkSize = numberOfParticles / numThreads; //Find out how many particles each thread is gonna take
    int leftover = numberOfParticles % numThreads; // Find out how many leftover particles if each thread took same amount

    int begin = 0;
    for (int threadIndex = 0; threadIndex < numThreads; threadIndex++){ // For every thread basically
        int end = begin + chunkSize; //Find the start index of the particle at the start of that threads range
        if (threadIndex < leftover){ // Basically adds 1 more particle to that thread if theres left over particles. Spreads leftover evenly rather than chucking it onto the end.
            end++;
        }
        threadList.push_back(std::thread(verletIntegrationMover, std::ref(particle_list), begin, end, dt)); //Actually starts that threads computation
        begin = end; // beginning of next thread is the end of the last. beginning is exclusive end is inclusive just like normal python.
    }

    for (std::thread &thread : threadList){ //check the actual thread
        thread.join(); //We wait for all threads to be finished before we carry on. We dont want to be doing ball collisions on a ball thats yet to be moved for that substep
    }
}

void threadedWallCollisions(std::vector<Particle>&particle_list, int numThreads) { 
    std::vector<std::thread> threadList;
    int numberOfParticles = static_cast<int>(particle_list.size()); //we turn things static cast because .size is unsigned size_t and is bad practise to leave it like that 
    int chunkSize = numberOfParticles / numThreads;
    int leftover = numberOfParticles % numThreads;

    int begin = 0;
    for (int threadIndex = 0; threadIndex < numThreads; threadIndex++){
        int end = begin + chunkSize;
        if (threadIndex < leftover){
            end++;
        }
        threadList.push_back(std::thread(particleWallCollisions, std::ref(particle_list), begin, end)); //this line is the only line changed between wall collisions and ball collisions. 
        begin = end;// We still keep both functions seperate because wall collisions has to happen after ballcollisions and verlet integration.
    }

    for (std::thread &thread : threadList){
        thread.join();
    }
}

void threadedBallCollisions(std::vector<Particle>&particle_list, spatialGrid&screenGrid, int numThreads) {
    std::vector<std::thread> threadList;
    int numStrips = numThreads*2; 
    int columnsPerStrip = screenGrid.totalColumns / numStrips; // columns per strip now calculated.
    while (columnsPerStrip < 2 && numStrips > 1) { // a strip must have atleast 2 columns. a thread is a core remember
        numStrips--;
        columnsPerStrip = screenGrid.totalColumns / numStrips;
    }
    int leftover = (screenGrid.totalColumns) % numStrips;
    int particleBegin = 0;
    int particleEnd = particleBegin;
    int columnEnd = 0;

    for(int phase = 0; phase < 2; phase++){
    for (int stripIndex = 0;stripIndex < numStrips;stripIndex++){ // loops through each strip (threads havent actually been made yet)
        if(stripIndex < leftover){ 
            // finds index for end
            particleEnd = screenGrid.cumulativeCellList[(columnEnd+(columnsPerStrip+1))*screenGrid.totalRows]; //particleindex for end
            columnEnd += columnsPerStrip+1;
            if((stripIndex+phase) % 2 == 0)threadList.push_back(std::thread(compute9ClosestCellsBalls,std::ref(particle_list), std::ref(screenGrid), particleBegin, particleEnd));;
            particleBegin = particleEnd;
        }
        else{
            particleEnd = screenGrid.cumulativeCellList[(columnEnd+(columnsPerStrip))*screenGrid.totalRows]; //particleindex for end
            columnEnd += columnsPerStrip;       
            if((stripIndex+phase) % 2 == 0)threadList.push_back(std::thread(compute9ClosestCellsBalls,std::ref(particle_list), std::ref(screenGrid), particleBegin, particleEnd));
            particleBegin = particleEnd;
        };
    }
    for (std::thread &thread : threadList){ //waits untill its finished joining
        thread.join();
    }

    threadList.clear(); 
    particleBegin = 0; 
    particleEnd = particleBegin;
    columnEnd = 0;
};
    
    // Compute the amount of columns per strip.
    // For every thread, threadList.push_back even ones then wait for join, then push back odd ones then wait for join.
    // The hardest part will be determining how many columns there should be per thread.

    //compute9ClosestCellsBalls(particle_list, screenGrid, 0, static_cast<int>(particle_list.size())); //What we call for threadList.push_back
}
