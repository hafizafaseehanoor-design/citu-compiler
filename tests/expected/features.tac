    a = 2
    b = 3
    c = 4
    r = 3.14
    ch = '7'
    Agar = 1
    t1 = b * c
    t2 = a + t1
    x = t2
    t3 = a - b
    t4 = t3 - c
    x = t4
    t5 = - a
    t6 = b + c
    t7 = t5 * t6
    t8 = t7 % 5
    x = t8
    t9 = r / 2.0
    r = t9
    t10 = a - 2
    arr[t10] = x
    t11 = a <= b
    t12 = b >= c
    t13 = t11 aur t12
    t14 = a != c
    t15 = nahi t14
    t16 = t13 ya t15
    ifFalse t16 goto L1
L2:
    t17 = x > 0
    ifFalse t17 goto L3
    t18 = x - 1
    x = t18
    t19 = x == 5
    ifFalse t19 goto L4
    goto L3
L4:
    goto L2
L3:
L1:
    read t20
    arr[0] = t20
    print ch
    print "done"
