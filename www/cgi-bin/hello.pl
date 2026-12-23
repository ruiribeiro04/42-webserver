#!/usr/bin/perl
use strict;
use warnings;

print "Content-Type: text/plain\r\n";
print "X-Cgi-Language: perl\r\n";
print "\r\n";
print "hello from perl\n";
print "method=$ENV{REQUEST_METHOD}\n";
print "query=$ENV{QUERY_STRING}\n";
