/* Runs the C99 checks of dwe_ui_backend.h: compiling them is the test, this only links them. */
unsigned dwe_ui_backend_c99_desktop(void);
unsigned dwe_ui_backend_c99_t0(void);

int main(void) {
  return dwe_ui_backend_c99_desktop() == 5u && dwe_ui_backend_c99_t0() == 7u ? 0 : 1;
}
