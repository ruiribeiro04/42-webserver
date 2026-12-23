<?php
header("Content-Type: text/plain");
header("X-Cgi-Language: php");
echo "hello from php\n";
echo "method=" . $_SERVER["REQUEST_METHOD"] . "\n";
echo "query=" . $_SERVER["QUERY_STRING"] . "\n";
?>
