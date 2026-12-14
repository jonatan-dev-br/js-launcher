#pragma once
#include <stdbool.h>

// Pede ao GoldHEN para tirar o app da sandbox.
// Necessario para ler /user/app e /system_data.
bool jb_enter(void);

// Devolve as credenciais originais (chamar antes de sair, se quiser).
void jb_leave(void);
