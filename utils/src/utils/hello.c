#include <utils/hello.h>

void saludar(char* quien) {
    printf("Hola desde %s!!\n", quien);
}

int iniciar_servidor(char* puerto, t_log* logger){
	
	struct addrinfo hints,* server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    getaddrinfo(NULL, puerto, &hints, &server_info);

    int socket_servidor = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);

    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int));

    bind(socket_servidor, server_info->ai_addr, server_info->ai_addrlen);

    listen(socket_servidor, SOMAXCONN);
    
    
    freeaddrinfo(server_info);

    log_info(logger, "%s", "Se inicio el servidor correctamente, queda escuchando");

    return socket_servidor;
}

int esperar_cliente(int socket_servidor, t_log* logger)
{
    log_info(logger, "Empiezo a esperar!, se supe que se une un cliente pero por ahora lo corto, despues lo pruebo con el grupo!");

	int socket_cliente = accept(socket_servidor,NULL,NULL);

	log_info(logger, "Se conecto un cliente!");

	return socket_cliente;
}

int32_t handshake_servidor(int socket_cliente, t_log* logger){
    ssize_t bytes;

    int32_t handshake_recibido;
    int32_t resultOk = 0;
    int32_t resultError = -1;

    // Recibimos el handshake del cliente
    bytes = recv(socket_cliente, &handshake_recibido, sizeof(int32_t), MSG_WAITALL);
    if(bytes == -1){
        error_show("Error en recv");
        send(socket_cliente, &resultError, sizeof(int32_t), 0);
        abort();
    }

    bytes = send(socket_cliente, &resultOk, sizeof(int32_t), 0);
    log_info(logger,"Handshake exitoso!");
    return handshake_recibido;
}
