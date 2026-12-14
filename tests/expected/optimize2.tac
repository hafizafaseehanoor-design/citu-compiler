    a = 6
    b = 7
    c = 1
    i = 0
    s = 0
    t1 = a * b
    t2 = t1 + c
    x = t2
    t3 = a * b
    t4 = t3 - c
    y = t4
    print x
    print y
L1:
    t5 = i < 5
    ifFalse t5 goto L2
    t6 = a * b
    t7 = s + t6
    t8 = i * 2
    t9 = t7 + t8
    s = t9
    t10 = i + 1
    i = t10
    goto L1
L2:
    print s
