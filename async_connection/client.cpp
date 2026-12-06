// Это реализация клиента чата. Для него необходимо:
// - создать файловый дескриптор сокета
// - подключиться по адресу и прикрепить подключение к сокету
// - отправить серверу имя пользователя, а затем поток сообщений

#include <network_common.hpp>

#include <iostream>
#include <string>
#include <cstring>
#include <exception>
using namespace std;

int main()
{
    Startup();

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
        port = static_cast<short>(stoi(line.substr(colon + 1)));
    }
    catch ( const exception& )
    {
        cerr << "Error occured: wrong IP address format" << endl;
        close(sock);
        return 1;
    }

    cout << "Enter your nickname:" << endl;

    string nickname;
    getline(cin, nickname);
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

    // Самым первым сообщением отправляем серверу имя пользователя
    if (send(sock, nickname.c_str(), static_cast<netsize_t>(nickname.size()), 0) <= 0)
    {
        cerr << "Error sending nickname: " << strerror( errno ) << endl;
        close(sock);
        return 1;
    }

    cout << "Connected, start writing messages!" << endl;

    while (true)
    {
        // Вводим значения, пока не отправим Ctrl + D (Ctrl + C) или не введем .exit
        getline(cin, line);
        if (line == ".exit" || cin.eof())
        {
            break;
        }

        // Пустые сообщения не отправляем
        if (line.empty())
        {
            continue;
        }

        // Отправляем сообщение на сервер
        if (send(sock, line.c_str(), static_cast<netsize_t>(line.size()), 0) <= 0)
        {
            cerr << "Server closed the connection" << endl;
            break;
        }
    }

    close(sock);

    Cleanup();
    return 0;
}
