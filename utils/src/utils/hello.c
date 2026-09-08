#include <utils/hello.h>

int crear_conexion(char* ip, char* puerto) {
    struct addrinfo hints, *servinfo;
    int err;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    err = getaddrinfo(ip, puerto, &hints, &servinfo);
    if (err != 0) {
        error_show("Error en getaddrinfo del cliente");
        return -1;
    }

    int socket_cliente = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
    if (socket_cliente == -1) {
        error_show("Error creando el socket cliente");
        freeaddrinfo(servinfo);
        return -1;
    }

    err = connect(socket_cliente, servinfo->ai_addr, servinfo->ai_addrlen);
    if (err == -1) {
        error_show("Error al conectar con el servidor");
        freeaddrinfo(servinfo);
        close(socket_cliente);
        return -1;
    }

    freeaddrinfo(servinfo);
    return socket_cliente;
}

void handshake_cliente(int socket_servidor, int32_t mi_id_modulo, t_log* logger) {
    ssize_t bytes;
    int32_t respuesta;
    
    bytes = send(socket_servidor, &mi_id_modulo, sizeof(int32_t), 0);
    if (bytes == -1) {
        log_error(logger, "Error al enviar el handshake de cliente");
        abort();
    }
    
    bytes = recv(socket_servidor, &respuesta, sizeof(int32_t), MSG_WAITALL);
    if (bytes <= 0) {
        log_error(logger, "Error al recibir la respuesta del handshake o servidor desconectado");
        abort();
    }

    if (respuesta == 0) {
        log_info(logger, "Handshake realizado exitosamente");
    } else {
        log_error(logger, "El servidor rechazó el handshake. Código: %d", respuesta);
        abort();
    }
}

//------------------PAQUETE-----------------------
t_paquete *crear_paquete(t_buffer *buffer, t_cod_operacion codigo_operacion){
    t_paquete* paquete = malloc(sizeof(t_paquete));

    paquete->codigo_operacion = codigo_operacion;
    paquete->buffer = buffer;

    return paquete; 
}

void enviar_paquete(t_paquete *paquete, int socket_recipiente){
    void* a_enviar = malloc(paquete->buffer->size + sizeof(t_cod_operacion) + sizeof(uint32_t));
    int offset = 0;

    memcpy(a_enviar + offset, &(paquete->codigo_operacion), sizeof(t_cod_operacion));
    offset += sizeof(t_cod_operacion);
    memcpy(a_enviar + offset, &(paquete->buffer->size), sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(a_enviar + offset, paquete->buffer->stream, paquete->buffer->size);

    ssize_t err = send(socket_recipiente, a_enviar, paquete->buffer->size + sizeof(t_cod_operacion) + sizeof(uint32_t), 0);
    if(err == -1){

        error_show("Error al enviar paquete");
        abort();
    }

    free(a_enviar);
    destruir_paquete(paquete);
}

void destruir_paquete(t_paquete *paquete){
    destruir_buffer(paquete->buffer);
    free(paquete);
    return;
}


t_paquete *recibir_paquete(int socket_emisor){
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->offset = 0;
    size_t bytes;
    
    /*bytes = recv(socket_emisor, &(paquete->codigo_operacion), sizeof(t_cod_operacion), 0);
    if(bytes == -1){
        error_show("Error en recv");
        abort();
    }*/
    
    bytes = recv(socket_emisor, &(paquete->codigo_operacion), sizeof(t_cod_operacion), MSG_WAITALL);
    //if(bytes == -1){
      if(bytes <= 0) {
        //error_show("Error en recv");
        //abort();
        free(paquete->buffer); 
        free(paquete); 
        return NULL;
    }
    
    bytes = recv(socket_emisor, &(paquete->buffer->size), sizeof(uint32_t), MSG_WAITALL);
    if(bytes == -1){
        error_show("Error en recv");
        abort();
    }
    
    if(paquete->buffer->size > 0){
        paquete->buffer->stream = malloc(paquete->buffer->size);
        bytes = recv(socket_emisor, paquete->buffer->stream, paquete->buffer->size, MSG_WAITALL);
        if(bytes <= 0){
            destruir_paquete(paquete);
            return NULL;
        }
    } else {
        paquete->buffer->stream = NULL;
    }

    return paquete;
}