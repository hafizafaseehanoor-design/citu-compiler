    t1 = 3 * 4
    t2 = 2 + t1
    y = t2
    t3 = y + 0
    x = t3
    t4 = x * 1
    x = t4
    t5 = 1 == 1
    ifFalse t5 goto L1
    print x
L1:
L2:
    t6 = 1 == 2
    ifFalse t6 goto L3
    print y
    goto L2
L3:
    t7 = - 5
    print t7
    t8 = x + y
    print t8
