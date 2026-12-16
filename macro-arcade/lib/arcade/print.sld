(define-library (arcade print)
  (export stamp turn-block block repeat-block print-plan)
  (import (scheme base))
  (begin
    ;; Painters return a list of (left top size quarter-turns) marks.
    (define-syntax stamp
      (syntax-rules () ((_) (lambda (x y size rot) (list (list x y size rot))))))
    (define-syntax turn-block
      (syntax-rules () ((_ pattern)
        (let ((paint pattern)) (lambda (x y size rot) (paint x y size (modulo (+ rot 1) 4)))))))
    (define (compose rows)
      (let ((n (apply max (cons (max 1 (length rows)) (map length rows)))))
        (lambda (x y size rot)
          (let ((s (quotient size n)))
            (let outer ((rs rows) (j 0) (marks '()))
              (if (null? rs) (reverse marks)
                  (let inner ((cs (car rs)) (i 0) (out marks))
                    (if (null? cs) (outer (cdr rs) (+ j 1) out)
                        (let ((u (case rot ((0) i) ((1) (- n 1 j)) ((2) (- n 1 i)) (else j)))
                              (v (case rot ((0) j) ((1) i) ((2) (- n 1 j)) (else (- n 1 i)))))
                          (inner (cdr cs) (+ i 1)
                                 (append (reverse ((car cs) (+ x (* s u)) (+ y (* s v)) s rot)) out)))))))))))
    (define-syntax block
      (syntax-rules () ((_ (cell ...) ...) (compose (list (list cell ...) ...)))))
    (define-syntax repeat-block
      (syntax-rules () ((_ pattern)
        (let ((unit pattern)) (block (unit (turn-block unit))
                                     ((turn-block (turn-block (turn-block unit))) (turn-block (turn-block unit))))))))
    (define (print-plan depth)
      (let grow ((n depth))
        (if (= n 0) (stamp) (repeat-block (grow (- n 1))))))))
