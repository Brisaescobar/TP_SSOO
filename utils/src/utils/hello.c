#include <utils/hello.h>

void saludar(char* quien) {
    printf("Hola desde %s!!\n", quien);
}
/*---------------------FUNCIONES-DE-INICIO--------------------------*/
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
/*---------------------FIN-DE-FUNCIONES-DE-INICIO--------------------------*/

/*---------------------------------FUNCIONES-DE-MENSAJERIA----------------------------------------*/

/*---------------------FUNCIONES-DE-BUFFER----------------------------*/
t_buffer *crear_buffer(uint32_t size){
    t_buffer* buffer = malloc(sizeof(t_buffer));
    
    buffer->size = size; 
    buffer->offset = 0;
    buffer->stream = malloc(size);
    
    return buffer;
}

void destruir_buffer(t_buffer *buffer){
    free(buffer->stream);
    free(buffer);
    return;
}

void agregar_a_buffer(t_buffer *buffer, void *data, uint32_t size){
    memcpy(buffer->stream + buffer->offset, data, size);
    buffer->offset += size;
    return;
}

void leer_buffer(t_buffer *buffer, void *data, uint32_t size){
    memcpy(data, buffer->stream + buffer->offset, size);
    buffer->offset += size;
    return;
}

char* leer_string_buffer(t_buffer *buffer){
    uint32_t size;
    leer_buffer(buffer, &size, sizeof(uint32_t));
    char* string = malloc(size + 1);
    leer_buffer(buffer, string, size);
    string[size]= '\0';
    return string;
}

void agregar_string_a_buffer(t_buffer *buffer, char *string){
    uint32_t size = strlen(string); //sin el +1, ya agrego el '\0' cuando lo leo del buffer
    agregar_a_buffer(buffer, &size, sizeof(uint32_t));
    agregar_a_buffer(buffer, string, size);
    return;
}

/*---------------------FIN-DE-FUNCIONES-DE-BUFFER----------------------------*/

/*---------------------FUNCIONES-DE-PAQUETE----------------------------*/

t_paquete *crear_paquete(t_buffer *buffer/*, t_cod_operacion codigo_operacion*/){
    t_paquete* paquete = malloc(sizeof(t_paquete));

    /*paquete->codigo_operacion = codigo_operacion;*/
    paquete->buffer = buffer;

    return paquete; 
}

void destruir_paquete(t_paquete *paquete){
    destruir_buffer(paquete->buffer);
    free(paquete);
    return;
}

void enviar_paquete(t_paquete *paquete, int socket_recipiente){

    /*-----------------------NUEVA-FORMA-------------------------*/
    int bytes = paquete->buffer->size + sizeof(uint32_t);

    void * a_enviar = serializar_paquete(paquete,bytes);
    /*-----------------------NUEVA-FORMA-------------------------*/

    ssize_t err = send(socket_recipiente, a_enviar, bytes /*paquete->buffer->size + ///sizeof(t_cod_operacion)/// + sizeof(uint32_t)*/, 0);
    if(err == -1){

        error_show("Error al enviar paquete");
        abort();
    }

    free(a_enviar);
    destruir_paquete(paquete);
}


t_paquete *recibir_paquete(int socket_emisor){
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->offset = 0;
    size_t bytes;
    
    //bytes = recv(socket_emisor, &(paquete->codigo_operacion), sizeof(t_cod_operacion), MSG_WAITALL);<-----------
    
      /*if(bytes <= 0) {
        //error_show("Error en recv");
        //abort();
        free(paquete->buffer); 
        free(paquete); 
        return NULL;
    }*/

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


void* serializar_paquete(t_paquete* paquete, int bytes)
{
	void * magic = malloc(bytes);
	int desplazamiento = 0;

	/*memcpy(magic + desplazamiento, &(paquete->codigo_operacion), sizeof(int));
	desplazamiento+= sizeof(int);*/
	memcpy(magic + desplazamiento, &(paquete->buffer->size), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
	desplazamiento+= paquete->buffer->size;

	return magic;
}
/*-----------------------FIN-DE-FUNCIONES-PAQUETE--------------------*/   

/*------------------------------------FIN-DE-FUNCIONES-DE-MENSAJERIA--------------------------------*/   
