set(SFILES main_m5.c tx.c buffer.c delay.c coef.c filter.c detector.c game.c trigger.c hitLedTimer.c invincibilityTimer.c lockoutTimer.c shot.c hapticTimer.c)
set(COMPS config driver esp_timer esp_adc lcd rx panel histogram neo sound c32k_16b)
idf_component_register(SRCS ${SFILES} INCLUDE_DIRS . PRIV_REQUIRES ${COMPS})
