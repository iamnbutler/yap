#pragma once
#include <random>
static auto switches(unsigned rate,unsigned seed,unsigned ms){
    std::mt19937 rng(seed+1193);
    std::normal_distribution<float> normal;
    std::vector<float> x(rate*ms/1000);
    double gain=.002*(1+(seed%16));
    for(unsigned i=0;i<x.size();i++)x[i]=gain*.005*(normal(rng)+.6*sin(377.*i/rate));
    for(unsigned onset:{seed%28,55+seed%70}){
        double f=450+rng()%1050,d=.018+.001*(rng()%37);
        for(unsigned i=rate*onset/1000;i<x.size();i++){
            double t=(i-rate*onset/1000)/double(rate);
            x[i]+=gain*exp(-t/d)*(normal(rng)+.8*cos(6.283185*f*t)+.45*cos(16.04*f*t));
        }
    }
    return x;
}
