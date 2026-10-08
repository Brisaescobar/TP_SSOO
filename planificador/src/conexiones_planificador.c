
#include "planificador.h"

void* hilo_servidor(void* generico) {
    int servidor_fd = *(int*) generico;
    
    while(true) {
        int cliente_fd = esperar_conexion(servidor_fd, logger);
        int32_t tipo_modulo = handshake_servidor(cliente_fd, logger);

        if (tipo_modulo == CORE) { 
        
            t_paquete* paquete = recibir_paquete(cliente_fd);
            
            if (paquete != NULL && paquete->codigo_operacion == OP_OK) {
                // ID usando la función de utils
                uint32_t id_core_recibido = leer_uint32_buffer(paquete->buffer);
                log_info(logger, "## Módulo: Core %d Conectado (Dispatch)", id_core_recibido);


                destruir_paquete(paquete);

                // 3. Devolver un paquete de respuesta para destrabar al Core (Checkpoint 1)
                t_buffer* buffer_resp = crear_buffer(0);
                t_paquete* paq_resp = crear_paquete(buffer_resp, OP_OK);
                enviar_paquete(paq_resp, cliente_fd);
            } else {
                log_warning(logger, "Error al recibir paquete de inicialización del Core");
            }
        }
    }
    return NULL;
}
