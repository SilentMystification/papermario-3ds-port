/* serialorder fixture: the store follows the assignment and the ASSERT. A parameter store is fine too. */
void load_partner_actor_like(void) {
    Actor* partnerActor;
    battleStatus->partnerActor = heap_malloc(sizeof(*partnerActor));
    partnerActor = battleStatus->partnerActor;
    ASSERT(partnerActor != nullptr);
    partnerActor->serial = pm_interp_serial(); /* FLKRX6 */
}
void initialize_printer_like(MessagePrintState* printer) {
    printer->serial = pm_interp_serial();
}
