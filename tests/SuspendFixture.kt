package aotfixture

interface Endpoint {
    suspend fun read(): String
}

suspend fun twoReads(endpoint: Endpoint): String {
    val first = endpoint.read()
    val second = endpoint.read()
    return if (first.length >= second.length) first else second
}

suspend fun nested(endpoint: Endpoint): String {
    val result = twoReads(endpoint)
    return if (result.isEmpty()) endpoint.read() else result
}

suspend fun immediate(endpoint: Endpoint, takeFastPath: Boolean): String =
    if (takeFastPath) "cached" else endpoint.read()
