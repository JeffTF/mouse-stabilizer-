#include <cmath>
#include <fstream>
#include <iostream>
#include <vector>
#include "Stabilizer.h"

int main() {
    Settings s=Settings::Defaults(); Stabilizer filter; std::ofstream csv("stabilizer_results.csv");
    csv << "polling_hz,sample,raw_x,raw_y,processed_x,processed_y\n";
    std::vector<PointDelta> rawGraph, outGraph;
    for (int hz : {125, 500, 1000, 4000, 8000}) {
      filter.Reset(); double rawEnergy=0, filteredEnergy=0, rawX=0, outX=0; const double dt=1.0/hz;
      for(int i=0;i<hz*5;i++) { // five seconds of slow tracking + deterministic hand jitter
        double rawx=1.0+0.28*std::sin(i*0.83)+0.11*std::sin(i*2.73);
        double rawy=0.24*std::sin(i*0.17)+0.15*std::sin(i*1.91);
        PointDelta out=filter.Process(rawx,rawy,dt,s); csv<<hz<<','<<i<<','<<rawx<<','<<rawy<<','<<out.x<<','<<out.y<<'\n';
        rawEnergy+=std::abs(rawy); filteredEnergy+=std::abs(out.y); rawX+=rawx; outX+=out.x;
        if (hz==1000 && i<300) { rawGraph.push_back({double(i),rawy}); outGraph.push_back({double(i),out.y}); }
      }
      std::cout << hz << " Hz: jitter change " << (1.0-filteredEnergy/rawEnergy)*100 << "% | displacement preservation " << (outX/rawX)*100 << "%\n";
    }
    std::ofstream svg("stabilizer_graph.svg"); svg << "<svg xmlns='http://www.w3.org/2000/svg' width='900' height='300' viewBox='0 0 900 300'><rect width='100%' height='100%' fill='white'/><text x='20' y='24' font-family='Segoe UI' font-size='16'>Raw vs stabilized transverse movement (1000 Hz)</text><line x1='20' y1='160' x2='880' y2='160' stroke='#999'/>";
    auto line=[&](const std::vector<PointDelta>& p,const char* color){ svg<<"<polyline fill='none' stroke='"<<color<<"' stroke-width='1.4' points='"; for(auto v:p) svg<<20+v.x*2.8<<','<<160-v.y*180<<' '; svg<<"'/>";}; line(rawGraph,"#d04a3a"); line(outGraph,"#1769aa"); svg<<"<text x='20' y='286' font-family='Segoe UI' font-size='12' fill='#d04a3a'>Raw</text><text x='65' y='286' font-family='Segoe UI' font-size='12' fill='#1769aa'>Stabilized</text></svg>";
    std::cout << "CSV: stabilizer_results.csv\nGraph: stabilizer_graph.svg\n";
}
