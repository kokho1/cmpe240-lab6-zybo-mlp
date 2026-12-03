void prepare_image(int image_index)
{
    // Clear the previous image
    for (int w = 0; w < NUM_WORDS; w++) {
        image_ddr[w] = 0;
    }

    // Convert 784 grayscale pixels into binary bits
    for (int p = 0; p < 784; p++) {

        if (test_img[image_index][p] >= THRESHOLD) {

            int word = p / 32;
            int bit  = p % 32;

            image_ddr[word] |= (1U << bit);
        }
    }
}
