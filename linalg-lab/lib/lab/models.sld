(define-library (lab models)
  (export tabulate make-table clamp lerp distance xy-row
          bridge-joints bars bridge-response bent-joints cart-position
          poster-pins project-poster convex-poster?
          island-pins island-basis warp-island
          track-pins track-derivatives track-basis sample-track)
  (import (scheme base) (scheme inexact) (plague linalg))
  (begin
    (define (tabulate n f)
      (let ((v (make-vector n)))
        (do ((i 0 (+ i 1))) ((= i n) v) (vector-set! v i (f i)))))
    (define (make-table rows cols f)
      (matrix rows cols (tabulate (* rows cols)
        (lambda (k) (f (quotient k cols) (modulo k cols))))))
    (define (clamp x a b) (max a (min b x)))
    (define (lerp a b t) (+ a (* t (- b a))))
    (define (distance p q)
      (sqrt (+ (square (- (car p) (car q))) (square (- (cdr p) (cdr q))))))
    (define (xy-row m i) (cons (matrix-ref m i 0) (matrix-ref m i 1)))
    (define (axis p j) (if (= j 0) (car p) (cdr p))))
  (include "bridge.scm" "poster.scm" "island.scm" "track.scm"))
