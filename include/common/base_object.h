#ifndef base_object_h
#define base_object_h

#include "macros.h"
#include "time_stamp.h"

#include <ostream>

namespace parallel_communicator
{

#define PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM

class PARALLEL_COMMUNICATOR_API base_object
{
public:
    base_object();
    virtual ~base_object();

    virtual void Register(base_object* object);
    virtual void UnRegister(base_object* object);
    virtual void Delete();

    virtual const char* GetClassName() const { return "base_object"; }
    virtual int         IsA(const char* name);
    virtual void        PrintSelf(std::ostream& os, int indent) const;
    virtual void        Modified() { time_.Modified(); }

    int reference_count_;

protected:
    time_stamp time_;
};

namespace detail
{
template <typename T> void release(T* object)
{
    if (object != nullptr)
    {
        object->Delete();
    }
}
}  // namespace detail

}  // namespace parallel_communicator

#endif
