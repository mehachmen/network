// Это реализация сервера чата с обработкой подключений в потоках. Для него необходимо:
// - создать файловый дескриптор сокета
// - закрепить сетевой адрес за сокетом
// - начать прослушивание сокета
// - принимать соединения, и для КАЖДОГО клиента запускать отдельный поток
// - в потоке получить от клиента имя пользователя, а затем поток его сообщений
// - выводить полученные данные на экран

#include <network_common.hpp>

#include <iostream>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
using namespace std;

// Все потоки выводят данные в одну и ту же консоль. Без синхронизации строки от разных
// клиентов могли бы перемешаться, поэтому каждый вывод выполняется под мьютексом
mutex coutMutex;

// Функция, которая работает в отдельном потоке и обслуживает одного клиента
// Адрес передается по значению: каждый поток получает свою копию строки. Ссылка на локальную
// переменную из цикла accept была бы опасна - переменная уничтожится раньше, чем поток закончит работу
void HandleConnection(socket_t client, string address)
{
    char data[1024];

    // Первое, что присылает клиент, - это имя пользователя
    ssize_t bytes = recv(client, data, static_cast<netsize_t>(sizeof(data)), 0);
    if (bytes <= 0)
    {
        {
            lock_guard lock(coutMutex);
            cout << address << " disconnected without sending a name" << endl;
        }
        close(client);
        return;
    }
    string username(data, static_cast<size_t>(bytes));

    {
        lock_guard lock(coutMutex);
        cout << username << " (" << address << ") joined the chat" << endl;
    }

    // Все дальнейшие данные от этого клиента - это поток его сообщений
    while (true)
    {
        bytes = recv(client, data, static_cast<netsize_t>(sizeof(data)), 0);
        if (bytes <= 0)
        {
            // 0 - клиент закрыл соединение, меньше 0 - ошибка. В обоих случаях работу с ним заканчиваем
            break;
        }

        lock_guard lock(coutMutex);
        cout << username << ": ";
        cout.write(data, bytes);
        cout << endl;
    }

    {
        lock_guard lock(coutMutex);
        cout << username << " left the chat" << endl;
    }

    // Клиент закончил общение - закрываем его сокет
    close(client);
}

int main()
{
    Startup();

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        cerr << "Error creating socket: " << strerror( errno ) << endl;
        return 1;
    }

#ifndef _WIN32
    // Разрешаем сразу переиспользовать адрес после перезапуска сервера,
    // иначе bind может вернуть "Address already in use"
    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif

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

    // Очередь ожидающих подключений делаем максимальной, чтобы несколько клиентов могли
    // подключиться одновременно
    rv = listen(sock, SOMAXCONN);
    if (rv == -1)
    {
        cerr << "Error listening socket: " << strerror( errno ) << endl;
        close(sock);
        return 1;
    }

    cout << "Started listening connections on " << address << ":" << port << endl;

    while (true)
    {
        // Сюда accept запишет адрес подключившегося клиента. socklen нужно заранее задать равным
        // размеру структуры: accept читает это значение как размер доступного буфера
        sockaddr_in clientAddress{};
        socklen_t socklen = sizeof(clientAddress);

        // Принимаем подключение, а если его нет - блокируемся и ждем
        socket_t client = accept(sock, reinterpret_cast< sockaddr* >( &clientAddress ), &socklen);
        if (client == INVALID_SOCKET)
        {
            cerr << "Error accepting client: " << strerror( errno ) << endl;
            break;
        }

        // Превращаем адрес клиента в строку вида 127.0.0.1:54321
        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddress.sin_addr, ip, sizeof(ip));
        string clientName = string(ip) + ":" + to_string(ntohs(clientAddress.sin_port));

        {
            lock_guard lock(coutMutex);
            cout << "Connected " << clientName << endl;
        }

        // Запускаем отдельный поток для этого клиента и отсоединяем его (detach):
        // поток работает сам по себе и завершится, когда клиент отключится
        thread(HandleConnection, client, clientName).detach();
    }

    close(sock);

    Cleanup();
    return 0;
}
