#include <network_common.hpp>

#include <iostream>
#include <cstring>
#include <csignal>
#include <vector>
using namespace std;

void Broadcast(const vector<pollfd_t>& pollStruct, size_t except, const char* data, ssize_t bytes)
{
    for (size_t i = 1; i < pollStruct.size(); ++i)
    {
        if (i != except)
        {
            send(pollStruct[i].fd, data, static_cast<netsize_t>(bytes), 0);
        }
    }
}

int main()
{
    Startup();
    signal(SIGPIPE, SIG_IGN);

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == -1)
    {
        cerr << "Error creating socket: " << strerror( errno ) << std::endl;
        return 1;
    }

    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));


    string address = "127.0.0.1";
    short port = 12345;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);


    int rv = bind(sock, reinterpret_cast< sockaddr* >( &addr ), sizeof(sockaddr_in));
    if (rv == -1)
    {
        cerr << "Error binding socket: " << strerror( errno ) << endl;
        close(sock); 
        return 1;
    }

    rv = listen(sock, 1);
    if (rv == -1)
    {
        cerr << "Error listening socket: " << strerror( errno ) << endl;
        close(sock);
        return 1;
    }

    cout << "Started listening connections on " << address << ":" << port << endl;

    vector<pollfd_t> pollStruct
    {
        {
            .fd = sock,
            .events = POLLIN,
            .revents = 0,
        }
    };

    char data[1024];
    while (true)
    {

        int n = poll(pollStruct.data(), pollStruct.size(), -1);
        if (n < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            cerr << "poll interrupted" << endl;
            break;
        }

        if (pollStruct[0].revents & POLLIN)
        {
            socket_t client = accept(sock, nullptr, nullptr);
            if (client == INVALID_SOCKET)
            {
                cerr << "Error accepting client: " << strerror( errno ) << endl;
            }
            else
            {
                cout << "Connected!" << endl;
                pollStruct.push_back(pollfd_t{ .fd = client, .events = POLLIN, .revents = 0 });
            }
        }


        for (size_t i = pollStruct.size(); i-- > 1; )
        {
            if (pollStruct[i].revents == 0)
            {
                continue;
            }


            ssize_t bytes = recv(pollStruct[i].fd, data, static_cast<netsize_t>(sizeof(data)), 0);
            if (bytes <= 0)
            {

                cout << "Disconnected!" << endl;
                close(pollStruct[i].fd);
                pollStruct.erase(pollStruct.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }

            cout.write(data, bytes);
            cout << endl;

            Broadcast(pollStruct, i, data, bytes);
        }
    }

    for (size_t i = 1; i < pollStruct.size(); ++i)
    {
        close(pollStruct[i].fd);
    }

    close(sock);

    Cleanup();
    return 0;
}