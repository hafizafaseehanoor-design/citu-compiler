    SIZE = 5
    i = 0
    a[0] = 7
    a[1] = 3
    a[2] = 0
    a[3] = 9
    a[4] = 0
L1:
    t1 = i < SIZE
    ifFalse t1 goto L2
    t2 = a[i]
    t3 = t2 == 0
    ifFalse t3 goto L3
    goto L2
L3:
    t4 = i + 1
    i = t4
    goto L1
L2:
    t5 = i < SIZE
    ifFalse t5 goto L4
    print "Pehla zero is index par hai: "
    print i
    goto L5
L4:
    print "Array mein koi zero nahi"
L5:
