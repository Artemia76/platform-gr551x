/*
 * Accès partagé à la pile BLE Goodix (en ROM). Le cœur l'initialise avant setup() ; les bibliothèques
 * (interface série BLE de MeshCore, console…) s'abonnent aux événements.
 *
 * Les services GATT ne peuvent être ajoutés qu'après l'événement BLE_COMMON_EVT_STACK_INIT :
 * gr551x_ble_on_ready() appelle la fonction donnée à ce moment-là (ou tout de suite si la pile est prête).
 * Les événements arrivent en contexte d'interruption.
 */
#pragma once

#include "gr551x_sdk.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*gr551x_ble_handler_t)(const ble_evt_t *evt);

#define GR551X_BLE_MAX_HANDLERS 4

int  gr551x_ble_add_handler(gr551x_ble_handler_t handler);   /* 0 si ok */
void gr551x_ble_on_ready(void (*cb)(void));
int  gr551x_ble_ready(void);
sdk_err_t gr551x_ble_init_error(void);                       /* erreur de ble_stack_init (0 si ok) */

/* Arrêt du BLE (extinction) : arrête les annonces, coupe les connexions ; gr551x_ble_stopped() le signale
 * aux bibliothèques, qui ne doivent plus relancer d'annonces. */
void gr551x_ble_stop(void);
int  gr551x_ble_stopped(void);

/* Changement de base GATT : Android (et iOS) gardent en cache les poignées GATT d'un appareil lié ; si une mise à
 * jour du firmware change la base (services ajoutés, retirés ou déplacés), le téléphone écrit et lit aux mauvaises
 * poignées. Au démarrage de la pile, le cœur compare une empreinte de l'image à celle mémorisée en NVDS ; si elle a
 * changé, ble_gatts_service_changed() marque toutes les liaisons et la pile envoie l'indication « Service Changed »
 * (0x2A05) à chaque appareil lié à sa prochaine connexion, qui redécouvre alors les services.
 * Renvoie 1 si l'image a changé à ce démarrage (indication programmée), 0 sinon. */
int      gr551x_ble_image_changed(void);
uint32_t gr551x_ble_image_fingerprint(void);

/* Interne au cœur */
void gr551x_ble_begin(void);

#ifdef __cplusplus
}
#endif
