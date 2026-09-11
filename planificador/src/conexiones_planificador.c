
#include "planificador.h"

int iniciar_servidor(char* puerto, t_log* logger){
    int err;
    int socket_servidor;
    struct addrinfo hints, *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    err = getaddrinfo(NULL, puerto, &hints, &server_info);
    if(err != 0){
        error_show("Error en getaddrinfo");
        abort();
    }

    socket_servidor = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);
    if(socket_servidor == -1){
        error_show("Error en socket");
        abort();
    }

    err = setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &(int){1}, sizeof(int));
    if(err == -1){
        error_show("Error en setsockopt");
        abort();
    }

    err = bind(socket_servidor, server_info->ai_addr, server_info->ai_addrlen);
    if(err == -1){
        error_show("Error en bind");
        abort();
    }

    err = listen(socket_servidor, SOMAXCONN);
    if(err == -1){
        error_show("Error en listen");
        abort();
    }

    freeaddrinfo(server_info);
    log_info(logger, "Listo para escuchar modulos");

    return socket_servidor;
}

int esperar_conexion(int socket_servidor, t_log* logger){
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    if(socket_cliente == -1){
        error_show("Error en accept");
        abort();
    }
    return socket_cliente;
}

int32_t handshake_servidor(int socket_cliente, t_log* logger){
    ssize_t bytes; 
    int32_t handshake_recibido;
    int32_t resultOk = 0;

    bytes = recv(socket_cliente, &handshake_recibido, sizeof(int32_t), MSG_WAITALL);
    if(bytes <= 0){
        error_show("Error en recv");
        abort();
    }

    bytes = send(socket_cliente, &resultOk, sizeof(int32_t), 0);
    if(bytes == -1){
        error_show("Error al enviar respuesta del handshake");
        abort(); 
    }
    return handshake_recibido;
}

void* hilo_servidor(void* generico) {
    int servidor_fd = *(int*) generico;
    int32_t tipo_modulo;
    
    while(true) {
        int cliente_fd = esperar_conexion(servidor_fd, logger);
        tipo_modulo = handshake_servidor(cliente_fd, logger);

        if (tipo_modulo == 1) { // Dispatch
            uint32_t id_core_recibido;
            recv(cliente_fd, &id_core_recibido, sizeof(uint32_t), MSG_WAITALL);

            t_core_conectado* nuevo_core = malloc(sizeof(t_core_conectado));
            nuevo_core->id = id_core_recibido;
            nuevo_core->fd_dispatch = cliente_fd;
            nuevo_core->fd_interrupt = -1;
            nuevo_core->job_actual = NULL;
            

            log_info(logger, "## Módulo: Core %d Conectado (Dispatch)", nuevo_core->id);

        } else if (tipo_modulo == 2) { // Interrupt
            uint32_t id_core_recibido;
            recv(cliente_fd, &id_core_recibido, sizeof(uint32_t), MSG_WAITALL);

            // Logica para ver que core se conecta
            log_info(logger, "## Módulo: Core %d Conectado (Interrupt)", id_core_recibido);

        } else {
            log_warning(logger, "Módulo desconocido intentó conectarse (FD %d)", cliente_fd);
            close(cliente_fd);
        }
    }
    return NULL;
}
