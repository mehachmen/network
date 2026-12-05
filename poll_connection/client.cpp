// Это реализация клиента. Для него необходимо:
// - создать файловый дескриптор сокета
// - подключиться по адресу и прикрепить подключение к сокету
// - читать/писать данные по сокету

#include <network_common.hpp>

#include <iostream>
#include <string>
#include <cstring>
#include <csignal>
#include <exception>
using namespace std;

int main()
{
    Startup();
    signal(SIGPIPE, SIG_IGN);

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        cerr << "Error creating socket: " << strerror( errno ) << endl;
        return 1;
    }

    cout << "Enter IP-address to connect to [xxx.xxx.xxx.xxx:ppppp]:" << endl;

    string line;
    getline(cin, line);

    string address;
    short port;
    try
    {
        size_t colon = line.find(':');
        if (colon == string::npos)
        {
            throw exception{};
        }
        address = line.substr(0, colon);
        port = static_cast<short>(std::stoi(line.substr(colon + 1)));
    }
    catch ( const exception& )
    {
        cerr << "Error occured: wrong IP address format" << endl;
        close(sock);
        return 1;
    }

    cout << "Enter your nickname:" << std::endl;

    string nickname;
    getline(std::cin, nickname);
    if (nickname.empty())
    {
        nickname = "Anonymous";
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);

    int rv = connect(sock, reinterpret_cast< sockaddr* >( &addr ), sizeof(sockaddr_in));
    if (rv == -1)
    {
        cerr << "Error connecting to server: " << strerror( errno ) << endl;
        close(sock);
        return 1;
    }

    cout << "Connected, start writing messages!" << endl;

    pollfd_t pollStruct[2]
    {
        { .fd = STDIN_FILENO, .events = POLLIN, .revents = 0 },
        { .fd = sock, .events = POLLIN, .revents = 0 },
    };

    char data[1024];
    while (true)
    {
        int n = poll(pollStruct, 2, -1);
        if (n < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            cerr << "poll interrupted" << endl;
            break;
        }

        if (pollStruct[0].revents & (POLLIN | POLLHUP))
        {
            getline(cin, line);
            if (line == ".exit" || cin.eof())
            {
                break;
            }

            if (line.empty())
            {
                continue;
            }

            line = nickname + ": " + line;
            send(sock, line.c_str(), static_cast<netsize_t>(line.size()), 0);
        }

        if (pollStruct[1].revents & (POLLIN | POLLHUP | POLLERR))
        {

            ssize_t bytes = recv(sock, data, static_cast<netsize_t>(sizeof(data)), 0);
            if (bytes <= 0)
            {
                cout << "Server closed the connection" << endl;
                break;
            }

            cout.write(data, bytes);
            cout << endl;
        }
    }

    close(sock);

    Cleanup();
    return 0;
}