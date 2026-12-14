    count = 0
    sum = 0.0
    print "Kitne numbers? "
    read n
L1:
    t1 = count < n
    ifFalse t1 goto L2
    read num
    t2 = sum + num
    sum = t2
    t3 = count + 1
    count = t3
    goto L1
L2:
    t4 = n > 0
    ifFalse t4 goto L3
    t5 = sum / n
    avg = t5
    print "Average: "
    print avg
    goto L4
L3:
    print "n zero hai, average nahi nikal sakta"
L4:
