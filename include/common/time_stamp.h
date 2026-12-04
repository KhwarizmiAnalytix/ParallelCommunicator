#ifndef time_stamp_h
#define time_stamp_h

namespace parallel_communicator
{

class time_stamp
{
public:
    void Modified()
    {
        static unsigned long counter = 0;
        time_                        = ++counter;
    }

    unsigned long GetMTime() const { return time_; }

private:
    unsigned long time_ = 0;
};

}  // namespace parallel_communicator

#endif
