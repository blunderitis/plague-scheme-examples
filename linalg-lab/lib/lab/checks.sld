(define-library (lab checks)
  (export check near? near-point?)
  (import (scheme base))
  (begin
    (define (check condition message) (unless condition (error message)))
    (define (near? a b) (< (abs (- a b)) 0.000001))
    (define (near-point? p q) (and (near? (car p) (car q)) (near? (cdr p) (cdr q))))))
