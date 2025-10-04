# Exercício Programa - Filtro de Realce Seletivo
Programas para aplicar um filtro de realce seletivo em uma imagem, paralelizado através de Pthreads, OpenMP e CUDA.

## Compilação
Os códigos foram compilados com os seguintes comandos
<pre>gcc -Wall -Wextra -lm seq.c -o seq</pre>
<pre>gcc -Wall -Wextra -lm pthreads.c -o pthreads</pre>
<pre>gcc -Wall -Wextra -lm -fopenmp omp.c -o omp</pre>
<pre>nvcc cuda.cu -o cuda</pre>

## Execução
Para executar a versão sequêncial do programa com os parâmetros M (limitante do raio variável do blur) = 7, limiar do sharpen = 128 e intensidade do realce = 1.25, onde input.ppm é a imagem de entrada e output.ppm é o arquivo de saída para a imagem resultante, o seguinte comando é utilizado:
<pre>./seq input.ppm output.ppm 7 128 1.25</pre>
Para os programas pthreads e omp, um parâmetro adicional é requerido no final do comando, especificando o número de threads que serão utilizadas:
<pre>./pthreads input.ppm output.ppm 7 128 1.25 8</pre>
<pre>./omp input.ppm output.ppm 7 128 1.25 8</pre>
Para executar a versão CUDA do algoritmo utiliza-se a mesma estrutura do programa sequencial:
<pre>./cuda input.ppm output.ppm 7 128 1.25</pre>

## Medição de tempo
O tempo de execução é medido a partir do momento em que a imagem de entrada é completamente lida na memória até o momento em que o último filtro é aplicado, sem considerar o tempo de escrita em disco.
