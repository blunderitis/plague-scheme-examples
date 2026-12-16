(define-library (plague sdl3)
  (export sdl-text-input! sdl-open-gl! sdl-wait-event sdl-swap!)
  (import (scheme base) (scheme eval) (scheme repl))
  (begin
    (define host (interaction-environment))
    (define sdl-text-input! (eval 'sdl-text-input! host))
    (define sdl-open-gl! (eval 'sdl-open-gl! host))
    (define sdl-wait-event (eval 'sdl-wait-event host))
    (define sdl-swap! (eval 'sdl-swap! host))))
