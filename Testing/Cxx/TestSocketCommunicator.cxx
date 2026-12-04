// This test tests parallel_socket_communicator.
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <sstream>

#include "parallel_socket_communicator.h"
#include "parallel_socket_controller.h"
#include "system_server_socket.h"

#define MESSAGE(x) std::cout << (is_server ? "SERVER" : "CLIENT") << ":" x << std::endl;

int main(int argc, char* argv[])
{
    bool is_server = false;
    for (int cc = 1; cc < argc; cc++)
    {
        if (argv[cc] &&
            (strcmp(argv[cc], "--server") == 0 || strcmp(argv[cc], "\"--server\"") == 0))
        {
            is_server = true;
            break;
        }
    }

    std::ostringstream stream;
    stream << std::filesystem::temp_directory_path().string() << "/TestSocketCommunicator."
           << (is_server ? "server" : "client") << ".log";

    // initialize the socket controller.
    std::shared_ptr<parallel_communicator::parallel_socket_controller> controller(
        parallel_communicator::parallel_socket_controller::New(),
        parallel_communicator::detail::release<parallel_communicator::parallel_socket_controller>);
    controller->Initialize(&argc, &argv);

    parallel_communicator::parallel_socket_communicator* comm =
        parallel_communicator::parallel_socket_communicator::SafeDownCast(
            controller->GetCommunicator());

    comm->SetReportErrors(1);
    comm->LogToFile(stream.str().c_str());

    if (is_server)
    {
        MESSAGE("Waiting on 10240");
        controller->WaitForConnection(10240);
    }
    else
    {
        MESSAGE("Connecting to 10240");
        controller->ConnectTo("localhost", 10240);
    }
    if (!comm->Handshake())
    {
        return EXIT_FAILURE;
    }
    MESSAGE("Connected.");

    int    idata = 0;
    double ddata = 0;

    for (int cc = 0; cc < 2; cc++)
    {
        MESSAGE("---- Test stage " << cc << "----");
        if (is_server)
        {
            idata = 10;
            ddata = 10.0;

            controller->Send(&idata, 1, 1, 101011);
            controller->Send(&ddata, 1, 1, 101012);
        }
        else
        {
            controller->Receive(&idata, 1, 1, 101011);
            controller->Receive(&ddata, 1, 1, 101012);

            if (idata != 10 || ddata != 10.0)
            {
                MESSAGE("ERROR: Communication failed!!!");
                return EXIT_FAILURE;
            }
        }
        MESSAGE("   .... PASSED!");
        // switch the flags so server becomes client and client becomes server and
        // ship messages around.
        is_server = !is_server;
    }
    MESSAGE("All's well!");

    return EXIT_SUCCESS;
}
