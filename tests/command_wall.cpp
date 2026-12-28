#include "command_wall.hpp"
#include <cassert>

int main() {
    using namespace office;
    CommandWall wall;
    Snapshot state;
    state.epoch=42;
    state.serverKey="office";
    state.online=true;
    wall.update(state);
    assert(wall.count()==1 && wall.number()==1 && !wall.subject(state,0,wall[0].assignment));
    for (int i=0;i<46;++i) {
        Person employee;
        employee.id="ses_"+std::to_string(i);
        state.order.push_back(employee.id);
        state.byId.emplace(employee.id,i);
        state.people.push_back(employee);
    }
    wall.update(state);
    assert(wall.count()==4 && wall.number()==1);
    const int first=wall[0].assignment;
    assert(wall.subject(state,0,first)==&state.people[0]);
    ++state.revision;
    state.people[0].activity="Editing";
    wall.update(state);
    assert(wall.subject(state,0,first)->activity=="Editing");
    ++state.people[0].run;
    assert(!wall.subject(state,0,first));
    wall.update(state);
    assert(!wall.subject(state,0,first));
    const int restarted=wall[0].assignment;
    assert(wall.subject(state,0,restarted)==&state.people[0]);
    std::swap(state.order[0],state.order[2]);
    wall.update(state);
    assert(!wall.subject(state,0,restarted));
    assert(wall.subject(state,0,wall[0].assignment)==&state.people[2]);
    wall.update(state,-1);
    assert(wall.number()==4 && wall[0].id=="ses_45" && wall[1].id.empty());
    const int last=wall[0].assignment;
    wall.update(state,1);
    assert(wall.number()==1 && !wall.subject(state,0,last));
    wall.update(state,-1);
    state.order.resize(15);
    wall.update(state);
    assert(wall.number()==1 && wall.count()==1 && wall[14].id=="ses_14");
    const int current=wall[0].assignment;
    state.online=false;
    assert(!wall.subject(state,0,current));
    wall.update(state);
    assert(wall[0].id.empty());
    state.online=true;
    ++state.epoch;
    wall.update(state);
    assert(!wall.subject(state,0,current));
    const int other=wall[0].assignment;
    state.serverKey="training";
    wall.update(state);
    assert(!wall.subject(state,0,other));
    assert(!wall.subject(state,-1,other) && !wall.subject(state,CommandWall::size,other));
}
