/* serialorder fixture: the CRASH1 form. The store runs before the assignment of partnerActor (a NULL local). */
void load_partner_actor_like(void) {
    Actor* partnerActor;
    battleStatus->partnerActor = heap_malloc(sizeof(*partnerActor));
    partnerActor->serial = pm_interp_serial(); /* FLKRX6 */
    partnerActor = battleStatus->partnerActor;
}
