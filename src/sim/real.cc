#include <vector>
#include <unordered_map>
#include <iostream>
#include <math.h>
#include <string>
#include "real.hh"
#include <algorithm>
#include <inttypes.h>
#include <cassert>
#include <limits>
#include <cstdlib>

const int num_cores = 8;
const int num_LLCs = 8;
const int num_slots = 16;
float IFRth=0.2;
float IMRth = 0.2;
const int interval_size = 70000*500;
extern uint64_t prevWakeUpTick=0;
bool first = true;
/*[i][j] is the priority of the jth core at ith LLC
this is set once per interval*/
//GAUTAM

/*scale the priority to num_slots and give assign the slots according to the priority,
 remainder is distributed equally lowest to highest*/
int slots[num_LLCs][num_slots];

int slot_index[num_LLCs];
/*
NOTES
for each LLC there a priority array
the LLC also has a bias wrt the placement of LLC and core

Initially all have equal priority
option decrement the counter untill in the 
*/ 

float LLC_acceses[num_LLCs][num_cores];//number of LLC accesses
float non_LLC[num_cores];//number of non LLC accesses
float ILLC[num_LLCs][num_cores];//number of instruction LLC
float IFM[num_LLCs][num_cores];//number of instruction accesses to DRAM
float storeLLC[num_LLCs][num_cores];
float storeNonLLC[num_cores];

int priority[num_LLCs][num_cores];//priority order of 
int priorityIdx=0;//this value will be returned
int priorities[num_cores] = {1,2,3,4,5,6,7,8};
int pn = 8;

void init(void){
	for(int llc=0;llc<num_LLCs;llc++){
		int slotidx=0;
		int core=0;
		slot_index[llc]=0;
		while(slotidx<num_slots){
			slots[llc][slotidx] = core;
			core = (core+1)%num_cores;
			slotidx++;
		}
	}
}

//returns the CORE whose message must be serviced
int getCoreToServe(int LLC, std::vector<int>& readyCores){
    /*if there is no message for the given function then
    call the function again untill you get it. 
    Call at max num_slots times(inefficient)
    The function returns -1 which will trigger the break*/
    //some logic on readyCores
    int loop_check=0;
    int res;
    do{
        res = slots[LLC][slot_index[LLC]];
        slot_index[LLC] = (slot_index[LLC]+1)%num_slots;
        loop_check++;
    }while(std::find(readyCores.begin(), readyCores.end(), res)==readyCores.end() && loop_check<num_slots);
    return res;
}


//calculates the priority of the CPUs in which messages must be serviced
//stores the priority in an array
void calculatePriority(uint64_t curTick){
    //for each LLC
    if(first){
    	init();
    	first=false;
    }
    if(curTick - prevWakeUpTick < interval_size){
        return;
    }    
    //std::cout<<"calculate "<<curTick <<',' << prevWakeUpTick<<'\n';
    prevWakeUpTick=curTick;
    for (int llc=0; llc<num_LLCs;llc++){
    //calculate the geometric mean of ISLs
        float product = 1;
        for(int i=0;i<num_cores;i++){
            if(LLC_acceses[llc][i] > 0){
                product*=non_LLC[i]/LLC_acceses[llc][i];
            }
        }
        float exp = (float)num_cores;
        exp = 1/exp;
        float ISL_GM = pow(product, exp);
        float priority_sum = 0;
        for(int core=0;core<num_cores;core++){
            //give higher priority to higher ISL=nonLLC/LLC
            //give higher priority to higher IFR
            //give higher priority to lower IFMR
            int pridx = pn-1;//define k
            float ISL = 0;
            if(LLC_acceses[llc][core]>0){
                ISL=non_LLC[core]/LLC_acceses[llc][core];
            }
            if(ISL_GM>0){
                while(ISL/ISL_GM < pridx && pridx>0){
                    pridx--;
                }
            }
            float IFR = 0;
            if(LLC_acceses[llc][core]){
                IFR = ILLC[llc][core]/LLC_acceses[llc][core];
            }
            if(IFR> IFRth){
                float IMR = 0;
                if(ILLC[llc][core] > 0){
                    IMR=IFM[llc][core]/ILLC[llc][core];
                }
                if(IMR> IMRth){
                    pridx++;
                }else{
                    pridx=pn-1;
                }
            }
            priority[llc][core] = priorities[pridx];
            priority_sum += priorities[pridx];
        }
        for(int slot=0;slot<num_slots;slot++){
            slots[llc][slot]=-1;
        }
        int slotidx = 0;
        for(int core=0;core<num_cores;core++){
            int core_slots = (priority[llc][core]*num_slots)/priority_sum;
            for(int i=0;i<core_slots;i++){
                slots[llc][slotidx]=core;
                slotidx++;
                if(slotidx>=num_slots){
                    break;
                }
            }
        }
        int core = 0;
        while(slotidx<num_slots){
            slots[llc][slotidx]=core;
            core=(core+1)%num_cores;
            slotidx++;
        }
    }
    //print();
    resetCounters();
}

//reset the counters to 0
void resetCounters(){
    for(int llc=0;llc<num_LLCs;llc++){
        for(int i=0;i<num_cores;i++){
            LLC_acceses[llc][i]=0;//number of LLC accesses
            non_LLC[i]=0;//number of non LLC accesses
            ILLC[llc][i]=0;//number of instruction LLC
            IFM[llc][i]=0;
            storeLLC[llc][i]=0;
            storeNonLLC[i]=0;
        }
    }
}

int getCoreFromROBName(std::string name){
    return stoi(name.substr(10,1)); 
}

int getCoreFromLSQName(std::string name){
    return stoi(name.substr(10,1));
}

int getCoreFromFetchName(std::string name){
    return stoi(name.substr(10,1));
}

//increments the counter for number of LLC accesses that of a core
void incrementLLC(uint64_t physAddr, std::string rob_name){
    int llc = (physAddr/64)%num_LLCs;
    int core = getCoreFromROBName(rob_name);
    LLC_acceses[llc][core]++;
}

//increments the counter for number of non LLC accesses
void incrementNonLLC(uint64_t physAddr, std::string rob_name){
    //int llc = (physAddr/64)%num_LLCs;
    int core = getCoreFromROBName(rob_name);
    non_LLC[core]++;
}

void incrementStoreLLC(uint64_t physAddr, std::string lsq_name){
    int llc = (physAddr/64)%num_LLCs;
    int core = getCoreFromLSQName(lsq_name);
    LLC_acceses[llc][core]++;
    storeLLC[llc][core]++;
}

void incrementStoreNonLLC(uint64_t physAddr, std::string lsq_name){
    //int llc = (physAddr/64)%num_LLCs;
    int core = getCoreFromLSQName(lsq_name);
    non_LLC[core]++;
    storeNonLLC[core]++;
}


//increment instruction fetch that go to the LLC
void incrementILLC(uint64_t physAddr, std::string name){
    int llc = (physAddr/64)%num_LLCs;
    int core = getCoreFromFetchName(name);
    ILLC[llc][core]++;
}

//increment Instruction miss at LLC
void incrementIFM(uint64_t physAddr, std::string name){
    int llc = (physAddr/64)%num_LLCs;
    int core = getCoreFromFetchName(name);
    IFM[llc][core]++;
}

void print(void){
	std::cout<<"LLC accesses \n";
	for(int i=0;i<num_LLCs;i++){
    for(int c=0; c<num_cores;c++){
      std::cout<<LLC_acceses[i][c]<<',';
    }
    std::cout<<'\n';
  }
  std::cout<<"non LLC accesses \n";
  for(int c=0; c<num_cores;c++){
  	std::cout<<non_LLC[c]<<',';
	}
	std::cout<<'\n';
  std::cout<<"ILLC accesses \n";
	for(int i=0;i<num_LLCs;i++){
    for(int c=0; c<num_cores;c++){
      std::cout<<ILLC[i][c]<<',';
    }
    std::cout<<'\n';
  }
  std::cout<<"IFM accesses \n";
	for(int i=0;i<num_LLCs;i++){
    for(int c=0; c<num_cores;c++){
      std::cout<<IFM[i][c]<<',';
    }
    std::cout<<'\n';
  }
  std::cout<<"StoreLLC accesses \n";
	for(int i=0;i<num_LLCs;i++){
    for(int c=0; c<num_cores;c++){
      std::cout<<storeLLC[i][c]<<',';
    }
    std::cout<<'\n';
  }
  std::cout<<"Store DRAM accesses \n";
    for(int c=0; c<num_cores;c++){
      std::cout<<storeNonLLC[c]<<',';
    }
    std::cout<<'\n';
  std::cout<<"slots\n";
  for(int i=0;i<num_LLCs;i++){
    for(int c=0; c<num_slots;c++){
      std::cout<<slots[i][c]<<',';
    }
    std::cout<<'\n';
  }
  std::cout<<"priorities\n";
    for(int i=0;i<num_LLCs;i++){
        for(int c=0; c<num_cores;c++){
            std::cout<<priority[i][c]<<',';
        }
        std::cout<<'\n';
    }
}

