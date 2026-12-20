// Included inside rb after Phase and Action. Only map animation time lives here.
inline double workSeconds(int minutes){
    return 1.2+7.2*minutes/(minutes+60.);
}
struct Activity {
    Action choice=Action::none;
    const char* title=nullptr;
    const char* label=nullptr;
    int minutes=0,reward=0;
    double duration=0,played=0,eta=0;
    bool soaked=false;
    const char* ending=nullptr;
    Phase after=Phase::running;
    double fraction()const{return duration>0?std::clamp(played/duration,0.,1.):0.;}
    std::string line()const{
        if(ending)return ending;
        if(soaked&&fraction()>=.45)return "recoverGear";
        return std::string(label)+(fraction()<.5?"Begin":"Mid");
    }
};
