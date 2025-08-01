#include "hardware/structs/rosc.h"
#include <string.h>
#include <time.h>
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/gpio.h"
#include "lwip/pbuf.h"
#include "lwip/tcp.h"
#include "lwip/dns.h"
#include "lwip/altcp_tcp.h"
#include "lwip/altcp_tls.h"
#include "lwip/apps/mqtt.h"
#include "lwip/apps/mqtt_priv.h"
#include <stdlib.h>
#include "hardware/adc.h"
#include "pico/stdlib.h"
#include "lwip/netif.h"
/**********************************************************************************/
#define LED_PIN 11  /// pino referente ao led verde que ascende simulando o acionamento do rele da bomba de combustivel
#define status_wifiOn 12 /// pino referente ao led azul que ascende quando ha comunicacao com o broker
#define status_wifiOff 13 /// pino referente ao led vermelho que ascende quando ou hÃ¡ qualquer tipo de problema de comunicacao
/**********************************************************************************/
#define BOTAO_PIN 5         // Pino para o botao
#define BOTAO1_PIN1 6         // Pino para o botao
/*************************************************************************************************** */
#define DEBUG_printf printf
#define MQTT_SERVER_HOST "192.168.1.159" ///endereco da maquina como servidor mqtt
#define MQTT_SERVER_PORT 1883 // porta do endereco mqtt
#define MQTT_TLS 0
#define BUFFER_SIZE 256
/***********************************************************************************/
char statusHabilitado[30] = "led ligado" ;   //string que que informa ao broker que o led esta ligado
char statusDesabilitado[30] = "led desligado" ;//string que que informa ao broker que o led esta desligado
char *estadoLed;//variavel que retorna ao servidor o estado do led
/****************************************************************************************/
char statusbotao1[40]= ""; ///variavel que informa ao broker o status do botao 1
char statusbotao2[40]= "";///variavell que informa ao broker o status do botao 2

// Funcoes que leem se os botoes estao pressionados
bool verificar_botao() {
    return gpio_get(BOTAO_PIN) == 0;  // Botao pressionado quando o pino esta em LOW

}

bool verificar_botao1() {
    return gpio_get(BOTAO1_PIN1) == 0;  // Botao pressionado quando o pino esta em LOW
}
/***********************************************************************************/
    
const char* topicOut = "embarcatec/sensores";    //Topico de saida do broker
const char* topicIn = "embarcatec/led";     //topico de entrada do broker

/***********************************************************************************/

typedef struct MQTT_CLIENT_T_ {
    ip_addr_t remote_addr;
    mqtt_client_t *mqtt_client;
    u32_t received;
    u32_t counter;
    u32_t reconnect;
} MQTT_CLIENT_T;
err_t mqtt_test_connect(MQTT_CLIENT_T *state);



static MQTT_CLIENT_T* mqtt_client_init(void) {
    MQTT_CLIENT_T *state = calloc(1, sizeof(MQTT_CLIENT_T));
    if (!state) {
        DEBUG_printf("Failed to allocate state\n");
        return NULL;
    }
    return state;
}

void dns_found(const char *name, const ip_addr_t *ipaddr, void *callback_arg) {
    MQTT_CLIENT_T *state = (MQTT_CLIENT_T*)callback_arg;
    if (ipaddr) {
        state->remote_addr = *ipaddr;
        DEBUG_printf("DNS resolved: %s\n", ip4addr_ntoa(ipaddr));
    } else {
        DEBUG_printf("DNS resolution failed.\n");
    }
}

void run_dns_lookup(MQTT_CLIENT_T *state) {
    DEBUG_printf("Running DNS lookup for %s...\n", MQTT_SERVER_HOST);
    if (dns_gethostbyname(MQTT_SERVER_HOST, &(state->remote_addr), dns_found, state) == ERR_INPROGRESS) {
        while (ip_addr_isany(&(state->remote_addr))) {
            cyw43_arch_poll();
            sleep_ms(10);
        }
    }
}

static void mqtt_pub_start_cb(void *arg, const char *topic, u32_t tot_len) {
    DEBUG_printf("Incoming message on topic: %s\n", topic);
}

/************FUNCAO QUE RECEBE A MENSAGEM DE ATIVAO DO LED********/
/**Aqui e feito o subscribe ao servidor mqtt* */
static void mqtt_pub_data_cb(void *arg, const u8_t *data, u16_t len, u8_t flags) {
    
    char buffer[BUFFER_SIZE];
    if (len < BUFFER_SIZE) {
        memcpy(buffer, data, len);
        buffer[len] = '\0';
        DEBUG_printf("Message received: %s\n", buffer);
        if (strcmp(buffer, "1") == 0) {  ///Se receber o valor 1 ele desliga o led
            gpio_put(LED_PIN, 0);
            estadoLed = statusDesabilitado;
        } else if (strcmp(buffer, "0") == 0) {///Se receber o valor 0 ele liga o led
            gpio_put(LED_PIN, 1);
            estadoLed = statusHabilitado;
        }
    } else {
        DEBUG_printf("Message too large, discarding.\n");
    }


}


static void mqtt_connection_cb(mqtt_client_t *client, void *arg, mqtt_connection_status_t status) {
    if (status == MQTT_CONNECT_ACCEPTED) {
        DEBUG_printf("MQTT connected.\n");
        gpio_put(status_wifiOn, 1);///Se conectar a rede ascende o led do wifiOn
        if (gpio_get(status_wifiOn == 1))
{
     gpio_put(status_wifiOff, 0); 
     //verifica se o led do wifiOn esta acionado e entao desliga o led do wifiOff

    } else {
        DEBUG_printf("MQTT connection failed: %d\n", status);
        }
    }
}

void mqtt_pub_request_cb(void *arg, err_t err) {
    //DEBUG_printf("Publish request status: %d\n", err);
}

void mqtt_sub_request_cb(void *arg, err_t err) {
    //DEBUG_printf("Subscription request status: %d\n", err);
}

err_t mqtt_test_publish(MQTT_CLIENT_T *state) {
    ///Pegamos todas as variaveis em concatenamos para fazer o publish ao servidor
    
    adc_select_input(4);//Nesse trecho iniciamos a leitura da temperatura interna do esp
    sleep_us(10);
    uint16_t raw_value = adc_read();
    const float conversion_factor = 3.3f / (1 << 12);
    float temperatura = 27.0f - ((raw_value * conversion_factor) - 0.706f) / 0.001721f;

    
    char buffer3[100] = "";
    strcat(buffer3, statusbotao1);
    strcat(buffer3, ",");
    strcat(buffer3, statusbotao2);
    strcat(buffer3, ",");
    strcat(buffer3, estadoLed);
    strcat(buffer3, ",");
    char tempStr[16];
    sprintf(tempStr, "%.2f", temperatura);
    strcat(buffer3, tempStr);

    printf(buffer3);///Pela serial podemos conferir se a mensagem enviada esta correta

    return mqtt_publish(state->mqtt_client, topicOut, buffer3, strlen(buffer3), 0, 0, mqtt_pub_request_cb, state);
    ///Enviamos a publish para o servidor
}

err_t mqtt_test_connect(MQTT_CLIENT_T *state) {
    struct mqtt_connect_client_info_t ci = {0};
    ci.client_id = "PicoW";
    return mqtt_client_connect(state->mqtt_client, &(state->remote_addr), MQTT_SERVER_PORT, mqtt_connection_cb, state, &ci);
    
}

void mqtt_run_test(MQTT_CLIENT_T *state) {
    state->mqtt_client = mqtt_client_new();
    if (!state->mqtt_client) {
        DEBUG_printf("Failed to create MQTT client\n");
        return;
    }

    if (mqtt_test_connect(state) == ERR_OK) {
        mqtt_set_inpub_callback(state->mqtt_client, mqtt_pub_start_cb, mqtt_pub_data_cb, NULL);
        mqtt_sub_unsub(state->mqtt_client, topicIn, 0, mqtt_sub_request_cb, NULL, 1);

        while (1) {
            cyw43_arch_poll();
            if (mqtt_client_is_connected(state->mqtt_client)) {
                mqtt_test_publish(state);
                sleep_ms(5000);
            } else {
                DEBUG_printf("Reconnecting...\n");
                gpio_put(status_wifiOff, 1); ///Se nao  conectar a rede ascende o o led  do wifioff
                sleep_ms(1000);
                mqtt_test_connect(state);
            }
        }
    }
}
/***************************************************************************/
/***************************************************************************/

int main() {
    stdio_init_all();
    gpio_init(LED_PIN);
    gpio_init(BOTAO_PIN);
    gpio_init(BOTAO1_PIN1);
    gpio_init(status_wifiOn);
    gpio_init(status_wifiOff);
    /**************************************** */
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_set_dir(status_wifiOn, GPIO_OUT);
    gpio_set_dir(status_wifiOff, GPIO_OUT);
    gpio_set_dir(BOTAO_PIN, GPIO_IN);
    gpio_pull_up(BOTAO_PIN);  // Habilita o resistor pull-up no pino do botao
    gpio_set_dir(BOTAO1_PIN1, GPIO_IN);
    gpio_pull_up(BOTAO1_PIN1);  // Habilita o resistor pull-up no pino do botao
/*********************************************************** */
    adc_init();
    adc_set_temp_sensor_enabled(true);

        if (gpio_get(LED_PIN == 1))
{ //Nessa condicional verificamos ao iniciar ao programa o estado do pino, se ele estiver ligado ele retorna ao servidor que o led pode ligar.
     estadoLed = statusDesabilitado;
}

    if (gpio_get(LED_PIN == 0))
{
     estadoLed = statusHabilitado;
     //Nessa condicional verificamos ao iniciar ao programa o estado do pino, se ele estiver desligado ele retorna ao servidor que o led nao pode ligar.
}


    while (1) {
        // Verificar o status do botao e entao informa em formato string para ser enviado
        if (verificar_botao()) {
            //printf("Botao 1 pressionado!\n");
            strcpy(statusbotao1, "Botao 1 pressionado");
        } 
         if (verificar_botao1()) {
            //printf("Botao2 pressionado!\n");
            strcpy(statusbotao2, "Botao 2 pressionado");
        } 
            sleep_ms(1000);
        }


    if (cyw43_arch_init()) {
        DEBUG_printf("Failed to initialize WiFi\n");
        return 1;
    }
    cyw43_arch_enable_sta_mode();

    if (cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD, CYW43_AUTH_WPA2_AES_PSK, 30000)) {
        DEBUG_printf("Failed to connect to WiFi\n");
        gpio_put(status_wifiOff, 1); ///Se nao  conectar a rede ascende o o led  do wifioff
        return 1;
    }

         
    MQTT_CLIENT_T *state = mqtt_client_init();
    run_dns_lookup(state);
    mqtt_run_test(state);

    cyw43_arch_deinit();

   return 0;
}
