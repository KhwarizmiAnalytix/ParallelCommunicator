#include "base_object.h"

#include <cstring>

namespace parallel_communicator
{

base_object::base_object() : reference_count_(1) {}

base_object::~base_object() = default;

void base_object::Register(base_object* /*object*/)
{
    ++reference_count_;
}

void base_object::UnRegister(base_object* /*object*/)
{
    if (--reference_count_ <= 0)
    {
        reference_count_ = 0;
        delete this;
    }
}

void base_object::Delete()
{
    UnRegister(nullptr);
}

int base_object::IsA(const char* name)
{
    return std::strcmp(name, "base_object") == 0;
}

void base_object::PrintSelf(std::ostream& os, int /*indent*/) const
{
    os << "reference_count_: " << reference_count_ << '\n';
}

}  // namespace parallel_communicator
