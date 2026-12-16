(define-library (arcade boss)
  (export define-pattern sequence parallel repeat-score rest-beats ring spiral arrange bullets hit?)
  (import (scheme base) (scheme cxr))
  (begin
    ;; A score is (duration . ((birth-tick direction) ...)). Durations are
    ;; independent of projectile lifetime so adjacent phrases can overlap.
    (define (rest-beats n) (list n))
    (define (burst offsets angle)
      (cons 4 (map (lambda (d) (list 0 (modulo (+ d angle) 8))) offsets)))
    (define (shift events n)
      (map (lambda (e) (list (+ n (car e)) (cadr e))) events))
    (define (join a b together?)
      (cons (if together? (max (car a) (car b)) (+ (car a) (car b)))
            (append (cdr a) (shift (cdr b) (if together? 0 (car a))))))
    (define-syntax sequence
      (syntax-rules () ((_) (rest-beats 0))
        ((_ a more ...) (join a (sequence more ...) #f))))
    (define-syntax parallel
      (syntax-rules () ((_) (rest-beats 0))
        ((_ a more ...) (join a (parallel more ...) #t))))
    (define-syntax repeat-score
      (syntax-rules () ((_ count expr)
        (let ((n count) (part expr))
          (let play ((i n)) (if (<= i 0) (rest-beats 0) (join part (play (- i 1)) #f)))))))
    ;; Emit new variadic formation macros. The inner ellipsis belongs to
    ;; the generated transformer, not to define-pattern.
    (define-syntax define-pattern
      (syntax-rules () ((_ name offsets)
        (define-syntax name
          (syntax-rules dots ()
            ((_ angle dots) (sequence (burst offsets angle) dots)))))))
    (define-pattern ring '(0 2 4 6))
    (define-pattern spiral '(0 4))
    (define (arrange layered? angle gap)
      (let ((rings (ring angle (+ angle 1)))
            (spirals (spiral (+ angle 1) (+ angle 2) (+ angle 3) (+ angle 4))))
        (repeat-score 3
          (if layered?
              (parallel rings (sequence (rest-beats gap) spirals))
              (sequence spirals (rest-beats gap) rings)))))
    (define velocity '#((3 0) (2 2) (0 3) (-2 2) (-3 0) (-2 -2) (0 -3) (2 -2)))
    (define (bullets s tick)
      (let loop ((events (cdr s)) (out '()))
        (if (null? events) (reverse out)
            (let* ((e (car events)) (age (- tick (car e))) (d (vector-ref velocity (cadr e))))
              (loop (cdr events)
                    (if (<= 0 age 30)
                        (cons (list (* age (car d)) (* age (cadr d))) out) out))))))
    (define (hit? points x y)
      (and (pair? points)
           (or (and (<= (abs (- x (caar points))) 3) (<= (abs (- y (cadar points))) 3))
               (hit? (cdr points) x y))))))
