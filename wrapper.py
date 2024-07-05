import socket
import os
import threading
import subprocess
from absl import flags

PORT = 50051

FLAGS = flags.FLAGS
work_done = False


def communicate(
    worker,
):  # TODO: check this, because my mind is not processing this right now
    global work_done
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sent_done = False
    sent_hello = False
    received_done = False
    while not received_done or not sent_done:
        if not sent_hello:
            try:
                s.connect((worker, PORT))
                s.send(b"HELLO")
                response = s.recv(1024)
                if response == b"HELLO" or response == b"DONE":
                    sent_hello = True
                    if response == b"DONE":
                        received_done = True
            except:  # noqa: E722
                pass
        if work_done and not sent_done:
            s.send(b"DONE")
            sent_done = True
        if not received_done:
            response = s.recv(1024)
            if response == b"DONE":
                received_done = True
    s.close()


def run(flags_obj):
    DATASET_DIR = flags_obj.data_dir
    EPOCHS = flags_obj.train_epochs
    BATCH_SIZE = flags_obj.batch_size
    TASK_ID = flags_obj.task_index
    MODEL = flags_obj.model

    command = f'{MODEL} --skip_eval --train_epochs={EPOCHS} --batch_size={BATCH_SIZE} --model_dir="/tmp/checkpointing" --data_dir={DATASET_DIR} --task_index={TASK_ID} --num_gpus=1'
    result = subprocess.run(command, shell=True)
    if result.returncode != 0:
        print("error executing the model")


def main():
    global work_done
    workers = os.environ["WRKS_ADDRS"]
    workers = workers.split(",")
    task_id = flags.FLAGS.task_index
    threads = []
    del workers[task_id]
    for worker in workers:
        threads.append(threading.Thread(target=communicate, args=(worker,)).start())
    run(flags.FLAGS)
    work_done = True
    for thread in threads:
        thread.join()


if __name__ == "__main__":
    main()
