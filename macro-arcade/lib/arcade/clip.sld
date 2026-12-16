(define-library (arcade clip)
  (export define-clip pose flight)
  (import (scheme base))
  (begin
    ;; The literal loop clause takes precedence over the generic track form.
    (define-syntax define-clip
      (syntax-rules (loop)
        ((_ name (loop duration) (track (t value) ...) ...)
         (define name (list duration #t (list (cons 'track (list (cons t value) ...)) ...))))
        ((_ name duration (track (t value) ...) ...)
         (define name (list duration #f (list (cons 'track (list (cons t value) ...)) ...))))))
    (define (sample keys t)
      (let scan ((ks keys) (v 0))
        (if (or (null? ks) (> (caar ks) t)) v (scan (cdr ks) (cdar ks)))))
    (define-syntax pose
      (syntax-rules () ((_ clip frame)
        (let* ((c clip) (tick frame)
               (t (if (cadr c) (modulo tick (car c)) (min tick (- (car c) 1)))))
          (map (lambda (track) (cons (car track) (sample (cdr track) t)))
               (list-ref c 2))))))
    (define-clip flight (loop 32)
      (lift (0 0) (3 8) (6 22) (9 38) (12 48) (16 52) (20 42) (24 25) (28 8) (30 0))
      (shadow (0 6) (6 5) (12 3) (24 4) (28 6))
      (spark (0 1) (4 0) (12 2) (18 0) (30 1)))))
